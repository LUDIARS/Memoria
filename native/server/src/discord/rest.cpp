// Domain: discord-integration
#include "discord/rest.hpp"

#include <algorithm>
#include <cmath>
#include <exception>

#include <portus/text.hpp>

#include "js/coerce.hpp"
#include "runtime/wait.hpp"

namespace memoria::server::discord {

using portus::Json;

namespace {

constexpr int kTimeoutMs = 15'000;
constexpr int kMaxRetries = 3;				//5xx と通信の失敗
constexpr int kMaxLimitedRetries = 5;		//429
constexpr double kLongestWaitSeconds = 15 * 60;
constexpr double kDefaultWaitSeconds = 1;
constexpr std::size_t kMaxRememberedBuckets = 512;
constexpr const char* kUserAgent = "DiscordBot (https://github.com/LUDIARS/Memoria, 1)";

enum Status { kUnauthorized = 401, kTooManyRequests = 429, kServerError = 500 };

std::chrono::milliseconds seconds_of(double written) {
	const double seconds = std::isfinite(written) && written >= 0 ? std::min(written, kLongestWaitSeconds) : kDefaultWaitSeconds;
	return std::chrono::milliseconds(static_cast<std::int64_t>(std::ceil(seconds * 1000)));
}

double number_header(const portus::FetchResponse& response, const char* name) {
	const std::string* const written = response.headers.find(name);
	return written ? js::to_number(Json(*written)) : std::nan("");
}

Json body_of(const portus::FetchResponse& response) {
	try {
		return response.body.empty() ? Json() : Json::parse(portus::utf8_decode_lossy(response.body));
	} catch (const portus::JsonError&) {
		return {};
	}
}

std::string refusal_text(int status, int code) {
	std::string text = "Discord answered " + std::to_string(status);
	if (code != 0) text += " (code " + std::to_string(code) + ")";
	return text;
}

int error_code(const Json& body) {
	constexpr double kLargest = 1'000'000;
	const double code = body.at("code").as_number();
	return code > 0 && code < kLargest ? static_cast<int>(code) : 0;
}

}

RestError::RestError(int status, int code) : std::runtime_error(refusal_text(status, code)), status_(status) {}

Json Rest::call(const Call& call) {
	int failures = 0;
	int limited = 0;
	for (;;) {
		wait_for_turn(call.bucket);
		portus::FetchResponse response;
		try {
			response = send_once(call);
		} catch (const portus::FetchCancelled&) {
			throw runtime::Stopped{};
		} catch (const portus::FetchError&) {
			if (++failures > kMaxRetries) throw;
			continue;
		}
		remember_limits(call.bucket, response);
		if (response.ok()) return body_of(response);
		if (response.status == kTooManyRequests && ++limited <= kMaxLimitedRetries) continue;
		if (response.status >= kServerError && ++failures <= kMaxRetries) continue;
		if (response.status == kUnauthorized && call.is_signed) {
			const std::lock_guard lock(mutex_);
			is_token_refused_ = true;
		}
		throw RestError(response.status, error_code(body_of(response)));
	}
}

portus::FetchResponse Rest::send_once(const Call& call) const {
	portus::FetchRequest request;
	request.method = call.method;
	request.headers = { { "User-Agent", kUserAgent } };
	if (call.is_signed) request.headers.emplace_back("Authorization", "Bot " + deps_.token);
	if (call.body) {
		request.headers.emplace_back("Content-Type", "application/json");
		request.body = call.body->dump();
	}
	request.timeout_ms = kTimeoutMs;
	request.cancel = deps_.stop;
	return portus::fetch(deps_.base + call.path, request);
}

void Rest::wait_for_turn(const std::string& bucket) {
	for (;;) {
		Clock::time_point free_at;
		{
			const std::lock_guard lock(mutex_);
			if (is_token_refused_) throw RestError(kUnauthorized, 0);
			const auto found = blocked_until_.find(bucket);
			free_at = std::max(all_blocked_until_, found == blocked_until_.end() ? Clock::time_point{} : found->second);
		}
		const Clock::time_point now = Clock::now();
		if (free_at <= now) return;
		runtime::wait_for(std::chrono::ceil<std::chrono::milliseconds>(free_at - now), deps_.stop);
	}
}

void Rest::remember_limits(const std::string& bucket, const portus::FetchResponse& response) {
	std::optional<Clock::time_point> free_at;
	bool is_for_all = false;
	if (response.status == kTooManyRequests) {
		const Json body = body_of(response);
		const Json* const wait = body.find("retry_after");
		free_at = Clock::now() + seconds_of(wait ? js::to_number(*wait) : number_header(response, "retry-after"));
		is_for_all = body.at("global").as_bool();
		deps_.log.warn("[discord] rate limited: " + bucket);
	} else if (number_header(response, "x-ratelimit-remaining") == 0) {
		free_at = Clock::now() + seconds_of(number_header(response, "x-ratelimit-reset-after"));
	}
	const std::lock_guard lock(mutex_);
	if (is_for_all) all_blocked_until_ = std::max(all_blocked_until_, *free_at);
	else if (free_at) {
		if (blocked_until_.size() >= kMaxRememberedBuckets) std::erase_if(blocked_until_, [now = Clock::now()](const auto& entry) { return entry.second <= now; });
		blocked_until_[bucket] = std::max(blocked_until_[bucket], *free_at);
	}
}

}
