// Domain: task-management
#include "tasks/actio_client.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include <portus/net.hpp>
#include <portus/text.hpp>

#include "net/web_url.hpp"

namespace memoria::server::tasks {

using portus::Json;

namespace {

constexpr int kTimeoutMs = 15'000;
constexpr std::chrono::milliseconds kTimerSlack{ 100 };		//時間切れは、端数の分だけ早く来る
constexpr std::size_t kMaxAnswerBytes = std::size_t{ 64 } << 20;
constexpr int kFirstRedirect = 300;
constexpr int kLastRedirect = 399;

constexpr const char* kTooLate = "Actio が時間内に答えません";
constexpr const char* kNoAddress = "Actio の番地 (ACTIO_URL) が設定されていません";
constexpr const char* kBadAddress = "Actio の番地 (ACTIO_URL) が正しくありません";

int remaining_ms(const std::optional<WaitUntil>& deadline) {
	if (!deadline) return kTimeoutMs;
	const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(*deadline - std::chrono::steady_clock::now()).count();
	if (left <= 0) throw ActioFailure("no time left to ask Actio", kTooLate);
	return static_cast<int>(std::min<std::int64_t>(left, kTimeoutMs));
}

std::string service_origin(const EnvLookup& env) {
	const std::string configured = env("ACTIO_URL").value_or("");
	if (configured.empty()) throw ActioFailure("ACTIO_URL is required (provided by the Actio Excubitor catalog)", kNoAddress);
	const std::optional<net::WebUrl> url = net::parse_web_url(configured);
	if (!url) throw ActioFailure("ACTIO_URL is not a URL", kBadAddress);
	if (!net::is_http(*url) || !url->username.empty() || !url->password.empty()) {
		throw ActioFailure("ACTIO_URL must be an HTTP(S) service URL without credentials", kBadAddress);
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
	} catch (const portus::FetchError& error) {
		const bool is_late = deadline_ && std::chrono::steady_clock::now() + kTimerSlack >= *deadline_;
		throw ActioFailure(error.what(), is_late ? kTooLate : "Actio に届きません");
	}
	if (response.status >= kFirstRedirect && response.status <= kLastRedirect) throw ActioFailure("Actio task API answered with a redirect", "Actio が別の番地へ回しました");
	if (!response.ok()) throw ActioError(response.status);
	try {
		return Json::parse(portus::utf8_decode_lossy(response.body));
	} catch (const portus::JsonError& error) {
		throw ActioFailure(error.what(), kUnreadable);
	}
}

}
