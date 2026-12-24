// Domain: task-management
#include "tasks/actio_client.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

#include <portus/net.hpp>
#include <portus/text.hpp>

#include "net/web_url.hpp"

namespace memoria::server::tasks {

using portus::Json;

namespace {

constexpr int kTimeoutMs = 15'000;
constexpr std::size_t kMaxAnswerBytes = std::size_t{ 64 } << 20;
constexpr int kFirstRedirect = 300;
constexpr int kLastRedirect = 399;

int remaining_ms(const std::optional<WaitUntil>& deadline) {
	if (!deadline) return kTimeoutMs;
	const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(*deadline - std::chrono::steady_clock::now()).count();
	if (left <= 0) throw std::runtime_error("no time left to ask Actio");
	return static_cast<int>(std::min<std::int64_t>(left, kTimeoutMs));
}

std::string service_origin(const EnvLookup& env) {
	const std::string configured = env("ACTIO_URL").value_or("");
	if (configured.empty()) throw std::runtime_error("ACTIO_URL is required (provided by the Actio Excubitor catalog)");
	const std::optional<net::WebUrl> url = net::parse_web_url(configured);
	if (!url) throw std::runtime_error("ACTIO_URL is not a URL");
	if (!net::is_http(*url) || !url->username.empty() || !url->password.empty()) {
		throw std::runtime_error("ACTIO_URL must be an HTTP(S) service URL without credentials");
	}
	return url->origin();
}

}

Json ActioClient::request(const std::string& path, const std::string& method, const std::optional<Json>& body) const {
	const std::string url = service_origin(env_) + path;
	portus::FetchRequest request;
	request.method = method;
	request.headers = { { "Accept", "application/json" } };
	if (body) {
		request.headers.emplace_back("Content-Type", "application/json");
		request.body = body->dump();
	}
	if (const std::string token = env_("ACTIO_API_TOKEN").value_or(""); !token.empty()) request.headers.emplace_back("Authorization", "Bearer " + token);
	request.timeout_ms = remaining_ms(deadline_);
	request.max_response_bytes = kMaxAnswerBytes;
	request.return_redirects = true;		//行き先の書かれた失敗の文を出さず、番号だけを残す
	request.cancel = stop_;
	portus::FetchResponse response;
	try {
		response = portus::fetch(url, request);
	} catch (const portus::FetchCancelled&) {
		throw runtime::Stopped{};
	}
	if (response.status >= kFirstRedirect && response.status <= kLastRedirect) throw std::runtime_error("Actio task API answered with a redirect");
	if (!response.ok()) throw ActioError(response.status);
	return Json::parse(portus::utf8_decode_lossy(response.body));
}

}
