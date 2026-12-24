// Domain: ai-hub
#include "llm/concordia_forward.hpp"

#include <exception>
#include <utility>

#include <portus/json.hpp>
#include <portus/net.hpp>
#include <portus/text.hpp>

#include "js/text.hpp"

namespace memoria::server::llm {

using portus::Json;

namespace {

constexpr const char* kDefaultUrl = "http://127.0.0.1:17330";
constexpr const char* kDefaultChannel = "memoria-cc-instructions";
constexpr int kTimeoutMs = 2000;
constexpr std::size_t kTextUnits = 4000;
constexpr std::size_t kMaxWaiting = 64;

std::string env_or(const EnvLookup& env, const char* name, const char* fallback) {
	std::string value = env(name).value_or("");
	return value.empty() ? fallback : value;
}

}

std::string format_forwarded(const ForwardedEvent& event) {
	std::string out = "[" + std::string(event.kind) + "] task=" + std::string(event.task) + " provider=" + std::string(event.provider);
	if (!event.model.empty()) out += " model=" + std::string(event.model);
	if (event.duration_ms) out += " duration=" + std::to_string(*event.duration_ms) + "ms";
	out += "\n" + js::slice_units(event.text, kTextUnits);
	const std::size_t units = portus::utf16_length(event.text);
	if (units > kTextUnits) out += " …(+" + std::to_string(units - kTextUnits) + " chars)";
	return out;
}

ConcordiaForwarder::ConcordiaForwarder(const EnvLookup& env, runtime::StopFlag stop, portus::Logger log) : stop_(std::move(stop)), log_(std::move(log)) {
	if (env("MEMORIA_CONCORDIA_FORWARD") != "1") return;
	url_ = env_or(env, "MEMORIA_CONCORDIA_URL", kDefaultUrl);
	while (!url_.empty() && url_.back() == '/') url_.pop_back();
	url_ += "/v1/chat";
	channel_ = env_or(env, "MEMORIA_CONCORDIA_CHANNEL", kDefaultChannel);
	sender_ = std::make_unique<portus::ThreadPool>(1, kMaxWaiting);
}

void ConcordiaForwarder::send(const ForwardedEvent& event) {
	if (!sender_) return;
	portus::FetchRequest request;
	request.method = "POST";
	request.headers = { { "content-type", "application/json; charset=utf-8" } };
	request.body = Json::object({
		{ "channel", channel_ },
		{ "session_id", nullptr },
		{ "author_label", "Memoria / " + std::string(event.task) },
		{ "text", format_forwarded(event) },
	}).dump();
	request.timeout_ms = kTimeoutMs;
	request.ignore_body = true;
	request.cancel = stop_;
	const bool is_queued = sender_->submit([url = url_, log = log_, request = std::move(request)] {
		try {
			(void)portus::fetch(url, request);
		} catch (const std::exception& error) {
			log.debug(std::string("[concordia] forward failed: ") + error.what());
		}
	});
	if (!is_queued) log_.debug("[concordia] forward dropped: too many waiting");
}

}
