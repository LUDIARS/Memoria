// Domain: service-runtime
#include "notifications/routes.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "net/web_url.hpp"

namespace memoria::server::notifications {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr std::size_t kMaxTitle = 200;
constexpr std::size_t kMaxBody = 2000;
constexpr std::size_t kMaxTag = 128;
constexpr std::size_t kMaxLabel = 128;
constexpr std::size_t kKeptRequests = 1000;
constexpr const char* kIcon = "/icon-192.svg";

bool is_label(const Json& value) {
	const std::string& text = value.as_string();
	return !text.empty() && text.size() <= kMaxLabel && std::ranges::all_of(text, [](char c) {
		return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || std::string_view("._:-").contains(c);
	});
}

//相対パスか http(s) だけ。javascript: などを、押したときに開かせない
bool is_safe_url(const std::string& url) {
	if (portus::starts_with(url, "/") && !portus::starts_with(url, "//")) return true;
	const std::optional<net::WebUrl> parsed = net::parse_web_url(url);
	return parsed && net::is_http(*parsed);
}

std::optional<std::string> problem_with_text(const Json& input) {
	const Json& title = input.at("title");
	if (portus::ecma_trim(title.as_string()).empty()) return "title is required";
	if (portus::utf16_length(title.as_string()) > kMaxTitle) return "title must be at most " + std::to_string(kMaxTitle) + " characters";
	const Json* body = input.find("body");
	if (body && !body->is_string()) return "body must be a string";
	if (body && portus::utf16_length(body->as_string()) > kMaxBody) return "body must be at most " + std::to_string(kMaxBody) + " characters";
	const Json* url = input.find("url");
	if (url && (!url->is_string() || !is_safe_url(url->as_string()))) return "url must be a relative path or an http(s) URL";
	const Json* tag = input.find("tag");
	if (tag && (tag->as_string().empty() || portus::utf16_length(tag->as_string()) > kMaxTag)) return "tag must be 1-" + std::to_string(kMaxTag) + " characters";
	return std::nullopt;
}

std::optional<std::string> problem_with_label(const Json& input, const std::string& field, bool is_required) {
	const Json& value = input.at(field);
	if (value.is_null()) return is_required ? std::optional(field + " is required") : std::nullopt;
	if (is_label(value)) return std::nullopt;
	return field + " must be 1-" + std::to_string(kMaxLabel) + " characters of letters, digits, '.', '_', ':' or '-'";
}

//決めていなければ「送り元:出来事:番号」
std::string tag_of(const Json& input) {
	if (input.at("tag").is_string()) return input.at("tag").as_string();
	std::string tag = input.at("source").as_string();
	for (const char* field : { "event", "task_id" }) {
		if (input.at(field).is_string()) tag += ":" + input.at(field).as_string();
	}
	return tag;
}

//alexa は、C++ 版へ移さなかった Alexa の結果。Node 版で設定していないときと同じ値にする
Reply accepted(Json push) {
	return http::json_reply(Json::object({ { "ok", true }, { "push", std::move(push) }, { "alexa", Json::object({ { "status", "disabled" } }) } }), 202);
}

Reply receive(const Deliver& deliver, SeenRequests& seen, const RequestContext& ctx) {
	const Json input = http::read_json(ctx).value_or(Json());
	const std::variant<Json, Rejection> payload = payload_of(input);
	if (const auto* rejection = std::get_if<Rejection>(&payload)) return http::error_reply(rejection->reason, 400);
	const Json& request_id = input.at("request_id");
	if (request_id.is_null()) return accepted(deliver(std::get<Json>(payload)));
	if (!seen.add(request_id.as_string())) return http::json_reply(Json::object({ { "ok", true }, { "duplicate", true } }), 202);
	try {
		return accepted(deliver(std::get<Json>(payload)));
	} catch (...) {
		seen.forget(request_id.as_string());
		throw;
	}
}

}

std::variant<Json, Rejection> payload_of(const Json& input) {
	if (!input.is_object()) return Rejection{ "body must be a JSON object" };
	if (auto problem = problem_with_text(input)) return Rejection{ std::move(*problem) };
	for (const char* field : { "source", "event", "task_id", "request_id" }) {
		if (auto problem = problem_with_label(input, field, std::string_view(field) == "source")) return Rejection{ std::move(*problem) };
	}
	return Json::object({
		{ "title", portus::ecma_trim(input.at("title").as_string()) }, { "body", input.at("body").as_string() },
		{ "url", input.at("url").is_string() ? input.at("url") : Json("/") }, { "tag", tag_of(input) }, { "icon", kIcon },
		{ "source", input.at("source") }, { "event", input.at("event") }, { "task_id", input.at("task_id") },
	});
}

bool SeenRequests::add(const std::string& id) {
	const std::lock_guard lock(mutex_);
	if (std::ranges::contains(ids_, id)) return false;
	ids_.push_back(id);
	if (ids_.size() > limit_) ids_.pop_front();
	return true;
}

void SeenRequests::forget(const std::string& id) {
	const std::lock_guard lock(mutex_);
	std::erase(ids_, id);
}

http::Routes routes(Deliver deliver) {
	return {
		portus::RouteDef("POST", "/api/notifications", [deliver = std::move(deliver), seen = std::make_shared<SeenRequests>(kKeptRequests)](RequestContext& ctx) {
			return receive(deliver, *seen, ctx);
		}),
	};
}

}
