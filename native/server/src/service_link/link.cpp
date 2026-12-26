// Domain: service-link
#include "service_link/link.hpp"

#include <chrono>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <utility>

#include <portus/cbor.hpp>
#include <portus/service_session.hpp>
#include <portus/service_trust.hpp>
#include <portus/tls_mutual.hpp>

namespace memoria::server::service_link {

namespace {

constexpr const char* kCernere = "cernere";

celeritas::Identity make_identity(const std::string& private_key_pem) {
	try {
		return { .certificate_pem = portus::tls_self_signed(private_key_pem), .private_key_pem = private_key_pem };
	} catch (const std::invalid_argument&) {
		throw std::runtime_error("MEMORIA_SERVICE_LINK_KEY is not an Ed25519 private key (PEM)");
	}
}

portus::ServiceLinkAnswer send(const celeritas::Peer& cernere, portus::ServiceLinkOperation operation, const std::string& service_auth, const portus::Json& params, std::chrono::milliseconds wait) {
	portus::CborEncoded body = portus::cbor_encode(params);
	if (!body.bytes) return { .body = std::nullopt, .reason = portus::to_string(body.failure) };
	celeritas::Answer answer = cernere.call({
		.operation = static_cast<std::uint16_t>(operation), .contract_version = portus::kServiceLinkVersion, .service_auth = service_auth, .params = *std::move(body.bytes),
	}, wait);
	if (answer.refused) return { .body = std::nullopt, .reason = answer.refused->message };
	return { .body = std::move(answer.body), .reason = std::move(answer.reason) };
}

}

struct ServiceLink::Impl {
	Impl(LinkConfig config, portus::Logger given_log, std::string cernere_local_name)
		: log(std::move(given_log)), trust(kOwnService, portus::ServicePeer{ .service = kCernere, .keys = config.cernere_keys }) {
		const auto write_log = [this](const std::string& line) { log.info("[service-link] " + line); };
		celeritas::Identity identity = make_identity(config.private_key_pem);
		key_sha256 = portus::tls_key_sha256(identity.certificate_pem).value();
		celeritas::Node::Started started = celeritas::Node::start({
			.service = kOwnService,
			.identity = std::move(identity),
			.peer_check = [this](const celeritas::PeerKey& key) { return trust.service_for_key(key.sha256); },
			.local = false,
			.log = write_log,
		});
		if (!started.node) throw std::runtime_error("cannot start the service link: " + std::string(celeritas::to_string(started.error)) + " " + started.detail);
		node = std::move(started.node);
		write_log("open. own key (SHA-256): " + key_sha256);
		const celeritas::Peer cernere = node->peer({ .service = kCernere, .local_name = std::move(cernere_local_name), .url = std::move(config.cernere_url) });
		session = std::make_unique<portus::ServiceSession>(trust, portus::ServiceSessionOptions{
			.client_id = std::move(config.client_id),
			.client_secret = std::move(config.client_secret),
			.key_sha256 = key_sha256,
			.call = [cernere](portus::ServiceLinkOperation operation, const std::string& service_auth, const portus::Json& params, std::chrono::milliseconds wait) {
				return send(cernere, operation, service_auth, params, wait);
			},
			.changed = [this] { node->recheck_peers(); },
			.cut = {},		//利用者に結び付くものを持たない
			.log = write_log,
		});
		session->start();
	}
	~Impl() { stop(); }
	Impl(const Impl&) = delete;
	Impl& operator=(const Impl&) = delete;

	//Cernere の答えを待っている session がすぐ戻れるように、運ぶ側を先に止める
	void stop() const {
		node->stop();
		session->stop();
	}

	const portus::Logger log;
	std::string key_sha256;
	portus::ServiceTrust trust;
	std::unique_ptr<celeritas::Node> node;
	std::unique_ptr<portus::ServiceSession> session;
};

ServiceLink::ServiceLink(LinkConfig config, portus::Logger log, std::string cernere_local_name)
	: impl_(std::make_unique<Impl>(std::move(config), std::move(log), std::move(cernere_local_name))) {}

ServiceLink::~ServiceLink() = default;

const std::string& ServiceLink::key_sha256() const {
	return impl_->key_sha256;
}

celeritas::Peer ServiceLink::peer(const celeritas::PeerAddress& address) const {
	return impl_->node->peer(address);
}

std::string ServiceLink::token_for(const std::string& service) const {
	return impl_->session->token_for(service).value_or("");
}

void ServiceLink::forget_token(const std::string& service) const {
	impl_->session->forget_token(service);
}

void ServiceLink::stop() {
	impl_->stop();
}

}
