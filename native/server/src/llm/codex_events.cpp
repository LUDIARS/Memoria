// Domain: ai-hub
#include "llm/codex_events.hpp"

#include <optional>

#include <portus/json.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"

namespace memoria::server::llm {

using portus::Json;

namespace {

constexpr std::size_t kMaxEventDepth = 256;

//文字列・文の並び・{ role, content / text } のどれかから文を取る。assistant 以外の発言は空
std::string content_text(const Json& value) {
	if (value.is_string()) return value.as_string();
	if (value.is_array()) {
		std::string out;
		for (const Json& part : value.items()) {
			const std::string text = content_text(part);
			if (text.empty()) continue;
			if (!out.empty()) out += '\n';
			out += text;
		}
		return out;
	}
	if (!value.is_object()) return "";
	if (const Json& role = value.at("role"); js::truthy(role) && role != Json("assistant")) return "";
	const Json& content = value.at("content");
	if (content.is_string() || content.is_array()) return content_text(content);
	return value.at("text").as_string();
}

std::string event_text(const Json& event) {
	const Json& payload = event.at("payload");
	const Json* candidates[] = {
		&event.at("message"), &event.at("text"), &event.at("delta"),
		&payload.at("message"), &payload.at("text"), &payload.at("delta"), &payload,
	};
	for (const Json* candidate : candidates) {
		if (std::string text = content_text(*candidate); !text.empty()) return text;
	}
	return "";
}

//出来事でない行 (起動の記録など) は nullopt
std::optional<Json> parse_event(std::string_view line) {
	try {
		return Json::parse(line, kMaxEventDepth);
	} catch (const portus::JsonError&) {
		return std::nullopt;
	}
}

}

std::string last_codex_message(std::string_view output) {
	std::string last;
	for (const std::string& line : portus::split(output, '\n')) {
		const std::optional<Json> event = parse_event(line);
		if (!event) continue;
		if (std::string text = event_text(*event); !text.empty()) last = std::move(text);
	}
	return last.empty() ? std::string(output) : last;
}

}
