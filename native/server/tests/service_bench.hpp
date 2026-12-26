// Domain: service-link
#pragma once
//テスト用: サービス間の接続の台。その場で作って捨てる鍵と、登録の一覧を配る偽の Cernere。番号と形は Cernere の spec/interface/service-link.md と同じ
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/pem.h>

#include <celeritas/node.hpp>
#include <portus/cbor.hpp>
#include <portus/crypto.hpp>
#include <portus/service_session.hpp>
#include <portus/tls_mutual.hpp>
#include <portus/util.hpp>

#include "service_link/link_config.hpp"

namespace memoria::server::testing_support {

//使い捨ての Ed25519 の鍵
class ThrowawayKey {
public:
	ThrowawayKey() : key_(EVP_PKEY_Q_keygen(nullptr, nullptr, "ED25519"), EVP_PKEY_free) {
		if (!key_) throw std::runtime_error("no key for the test");
	}
	[[nodiscard]] std::string pem() const {
		const std::unique_ptr<BIO, decltype(&BIO_free)> bio(BIO_new(BIO_s_mem()), BIO_free);
		PEM_write_bio_PrivateKey(bio.get(), key_.get(), nullptr, nullptr, 0, nullptr, nullptr);
		std::string out(static_cast<std::size_t>(BIO_pending(bio.get())), '\0');
		std::size_t length = 0;
		if (BIO_read_ex(bio.get(), out.data(), out.size(), &length) != 1 || length != out.size()) throw std::runtime_error("cannot write the test key");
		return out;
	}
	[[nodiscard]] celeritas::Identity identity() const { return { .certificate_pem = portus::tls_self_signed(pem()), .private_key_pem = pem() }; }
	[[nodiscard]] std::string fingerprint() const { return portus::tls_key_sha256(identity().certificate_pem).value(); }
	[[nodiscard]] std::string public_key() const {
		std::string out(32, '\0');
		std::size_t length = out.size();
		EVP_PKEY_get_raw_public_key(key_.get(), reinterpret_cast<unsigned char*>(out.data()), &length);		// NOLINT(cppcoreguidelines-pro-type-reinterpret-cast): OpenSSL の口の型 (§C2.5)
		return out;
	}
	//PASETO v4.public
	[[nodiscard]] std::string sign(const std::string& message) const {
		const std::string header = "v4.public.";
		const std::string signed_text = le64(4) + piece(header) + piece(message) + piece("") + piece("");
		const std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> context(EVP_MD_CTX_new(), EVP_MD_CTX_free);
		std::string signature(64, '\0');
		std::size_t length = signature.size();
		if (EVP_DigestSignInit(context.get(), nullptr, nullptr, nullptr, key_.get()) != 1
			|| EVP_DigestSign(context.get(), reinterpret_cast<unsigned char*>(signature.data()), &length,		// NOLINT(cppcoreguidelines-pro-type-reinterpret-cast): OpenSSL の口の型 (§C2.5)
				   reinterpret_cast<const unsigned char*>(signed_text.data()), signed_text.size()) != 1) {		// NOLINT(cppcoreguidelines-pro-type-reinterpret-cast): OpenSSL の口の型 (§C2.5)
			throw std::runtime_error("cannot sign in the test");
		}
		return header + portus::base64url_encode(message + signature);
	}

private:
	static std::string le64(std::uint64_t value) {
		std::string out;
		for (int i = 0; i < 8; ++i, value >>= 8) out.push_back(static_cast<char>(value & 0xFF));
		return out;
	}
	static std::string piece(const std::string& text) { return le64(text.size()) + text; }

	std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key_;
};

inline std::string unique_name(const std::string& service) {
	static const std::string run = ThrowawayKey().fingerprint().substr(0, 12);
	static std::atomic<int> count{ 0 };
	return service + "-" + run + "-" + std::to_string(++count);
}

inline std::string encoded(const portus::Json& body) {
	return portus::cbor_encode(body).bytes.value();
}

inline std::unique_ptr<celeritas::Node> opened(celeritas::NodeOptions options) {
	auto started = celeritas::Node::start(std::move(options));
	if (!started.node) throw std::runtime_error("test node: " + started.detail);
	return std::move(started.node);
}

//Memoria とつながる相手の登録。inbound は相手から Memoria を、outbound は Memoria から相手を呼んでよい
inline portus::Json peer_entry(const std::string& service, const std::string& key, bool inbound, bool outbound, const std::vector<std::string>& scopes = {}) {
	portus::Json out = portus::Json::object({ { "service", service }, { "keys", portus::Json::array({ key }) }, { "generation", 1 }, { "inbound", inbound }, { "outbound", outbound } });
	out.set("scopes", portus::Json(std::vector<portus::Json>(scopes.begin(), scopes.end())));
	return out;
}

//Memoria に、決めた登録の一覧だけを配る Cernere
class FakeCernere {
public:
	FakeCernere(std::string memoria_key, std::vector<portus::Json> peers) : memoria_key_(std::move(memoria_key)), peers_(std::move(peers)) {
		celeritas::NodeOptions options;
		options.service = "cernere";
		options.local_name = local_name;
		options.identity = key_.identity();
		options.peer_check = [this](const celeritas::PeerKey& key) { return key.sha256 == memoria_key_ ? std::optional<std::string>("memoria") : std::nullopt; };
		options.verify = [](const celeritas::Credentials& credentials) -> std::optional<celeritas::Caller> {
			const bool is_opening = credentials.operation == static_cast<std::uint16_t>(portus::ServiceLinkOperation::open_session);
			if (credentials.service_auth != (is_opening ? "memoria-client:throwaway" : "own-token")) return std::nullopt;
			return celeritas::Caller{ .service = credentials.connected_service };
		};
		add(options, portus::ServiceLinkOperation::open_session, [this](const portus::Json&) {
			return portus::Json::object({ { "session", "s1" }, { "token", "own-token" }, { "expiresInMs", 900000 }, { "register", view() } });
		});
		add(options, portus::ServiceLinkOperation::issue_service_auth, [this](const portus::Json& params) {
			return portus::Json::object({ { "token", token("memoria", params.at("audience").as_string(), memoria_key_) }, { "expiresInMs", 900000 } });
		});
		add(options, portus::ServiceLinkOperation::wait_register, [](const portus::Json&) {
			std::this_thread::sleep_for(std::chrono::milliseconds(200));
			return portus::Json::object();
		});
		node_ = opened(std::move(options));
	}
	~FakeCernere() { node_->stop(); }
	FakeCernere(const FakeCernere&) = delete;
	FakeCernere& operator=(const FakeCernere&) = delete;

	[[nodiscard]] std::string fingerprint() const { return key_.fingerprint(); }

	//subject が audience を呼ぶための資格。key は、subject が接続で示す鍵の指紋
	[[nodiscard]] std::string token(const std::string& subject, const std::string& audience, const std::string& key) const {
		const std::int64_t now = portus::now_ms();
		return signer_.sign(portus::Json::object({ { "kind", "service" }, { "sub", subject }, { "aud", audience }, { "cnf", portus::Json::object({ { "spki", key } }) },
			{ "gen", 1 }, { "iat", portus::iso_time(now) }, { "exp", portus::iso_time(now + 900000) } }).dump());
	}

	const std::string local_name = unique_name("cernere");

private:
	template <class Answer>
	static void add(celeritas::NodeOptions& options, portus::ServiceLinkOperation operation, Answer answer) {
		options.operations.push_back({ .number = static_cast<std::uint16_t>(operation),
			.contract_versions = { portus::kServiceLinkVersion },
			.errors = { .version_unsupported = 0x0501, .unauthenticated = 0x0502, .busy = 0x0506, .unavailable = 0x0507 },
			.handle = [answer](celeritas::Request&& request, const celeritas::Reply& reply) { reply.finish(encoded(answer(request.params))); } });
	}
	[[nodiscard]] portus::Json view() const {
		return portus::Json::object({ { "revision", "1" },
			{ "signingKeys", portus::Json::array({ portus::Json::object({ { "kid", "v1" }, { "publicKey", portus::base64_encode(signer_.public_key()) } }) }) },
			{ "peers", peers_ } });
	}

	const ThrowawayKey key_;
	const ThrowawayKey signer_;
	const std::string memoria_key_;
	const std::vector<portus::Json> peers_;
	std::unique_ptr<celeritas::Node> node_;
};

//Cernere につなぐための、Memoria の設定
inline service_link::LinkConfig test_link_config(const ThrowawayKey& own, const FakeCernere& cernere) {
	return { .private_key_pem = own.pem(), .cernere_keys = { cernere.fingerprint() }, .cernere_url = "", .client_id = "memoria-client", .client_secret = "throwaway", .concordia_url = "" };
}

}
