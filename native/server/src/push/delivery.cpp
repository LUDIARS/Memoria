// Domain: service-runtime
#include "push/delivery.hpp"

#include <chrono>
#include <cstddef>
#include <optional>
#include <vector>

#include <portus/crypto.hpp>

#include "net/known_service.hpp"
#include "net/public_hop.hpp"

namespace memoria::server::push {

namespace {

constexpr std::chrono::milliseconds kTimeout{ 8'000 };		//知らせを頼む側 (Actio) は 10 秒で諦めて出し直すので、それより先に答える
constexpr const char* kKeepSeconds = "2419200";		//端末が寝ていれば、4 週間まで預かってもらう
constexpr std::size_t kPublicKeyBytes = 65;
constexpr std::size_t kMinAuthBytes = 16;
constexpr const char* kDocumentationAddress = "203.0.113.1";		//RFC 5737

net::WebUrl parse_endpoint(const std::string& endpoint) {
	std::optional<net::WebUrl> url = net::parse_web_url(endpoint);
	if (!url || url->protocol != "https:") throw std::invalid_argument("The subscription endpoint must be an https: URL");
	return *std::move(url);
}

//ブラウザの鍵の書き方の揺れ (標準の base64、余りビット) を Portus の読む形にそろえる
portus::SubscriptionKeys normalized(const portus::SubscriptionKeys& keys) {
	const std::string public_key = portus::base64_decode_lenient(keys.p256dh);
	if (public_key.size() != kPublicKeyBytes) throw std::invalid_argument("The subscription p256dh value should be 65 bytes long.");
	const std::string auth = portus::base64_decode_lenient(keys.auth);
	if (auth.size() < kMinAuthBytes) throw std::invalid_argument("The subscription auth key should be at least 16 bytes long");
	return { portus::base64url_encode(public_key), portus::base64url_encode(auth) };
}

//名前も番地も見ずに、base へだけつなぐ
net::PublicNetwork network_to(const net::WebUrl& base) {
	const net::IpAddress address = net::parse_ip_address(base.bare_hostname()).value_or(net::IpAddress{});
	net::PublicNetwork network;
	network.lookup = [](const std::string&) { return std::vector{ *net::parse_ip_address(kDocumentationAddress) }; };
	network.connect = [address, port = base.effective_port()](const net::IpAddress&, int, const net::Patience& patience) { return net::connect_to(address, port, patience); };
	return network;
}

}

Post push_service(const EnvLookup& env, runtime::StopFlag stop) {
	const std::string stand_in = net::service_base(env, "MEMORIA_PUSH_SERVICE_BASE", "");
	const std::optional<net::WebUrl> base = net::parse_web_url(stand_in);
	if (!stand_in.empty() && (!base || !net::parse_ip_address(base->bare_hostname()))) throw std::invalid_argument("MEMORIA_PUSH_SERVICE_BASE must be http://<IP address>:<port>");
	return [stop = std::move(stop), network = base ? network_to(*base) : net::PublicNetwork{}, is_plain = base.has_value()](
		const std::string& endpoint, const portus::HeaderList& headers, const std::string& body) {
		net::WebUrl url = parse_endpoint(endpoint);
		if (is_plain) url.protocol = "http:";
		return net::post_public_hop(url, headers, body, net::Patience(kTimeout, stop), network);
	};
}

void deliver(const portus::PushSubscription& target, const std::string& payload, const portus::VapidKeys& sender, const Post& post) {
	const std::string sealed = portus::encrypt_payload(normalized(target.keys), payload);
	const portus::HeaderList headers = {
		{ "TTL", kKeepSeconds }, { "Content-Type", "application/octet-stream" }, { "Content-Encoding", "aes128gcm" },
		{ "Authorization", portus::create_vapid_authorization(sender, parse_endpoint(target.endpoint).origin()) }, { "Urgency", "normal" },
	};
	const int status = post(target.endpoint, headers, sealed);
	if (status < 200 || status > 299) throw DeliveryRefused(status);
}

}
