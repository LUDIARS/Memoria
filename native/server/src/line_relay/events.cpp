// Domain: line-integration
#include "line_relay/events.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string_view>
#include <utility>

#include <portus/text.hpp>

#include "js/text.hpp"

namespace memoria::server::line_relay {

using portus::Json;

namespace {

std::optional<std::string> text_at(const Json& object, std::string_view key) {
	const std::string& text = object.at(key).as_string();
	return text.empty() ? std::nullopt : std::optional(text);
}

std::optional<std::string> talk_of(const Json& source) {
	const std::string& type = source.at("type").as_string();
	const char* key = type == "user" ? "userId" : type == "group" ? "groupId" : type == "room" ? "roomId" : nullptr;
	const std::optional<std::string> id = key ? text_at(source, key) : std::nullopt;
	if (!id) return std::nullopt;
	return type + ":" + *id;
}

struct Range {
	std::size_t index = 0;		//UTF-16 の単位
	std::size_t length = 0;
};

//text の中に収まる、ボット自身へのメンションの場所。後ろから順に
std::vector<Range> self_mentions(const std::string& text, const Json& mention) {
	const auto units = static_cast<double>(portus::utf16_length(text));
	std::vector<Range> found;
	for (const Json& item : mention.at("mentionees").items()) {
		if (!item.at("isSelf").as_bool() || !item.at("index").is_number() || !item.at("length").is_number()) continue;
		const double index = item.at("index").as_number();
		const double length = item.at("length").as_number();
		if (std::trunc(index) != index || std::trunc(length) != length || index < 0 || length <= 0 || index + length > units) continue;
		found.push_back({ static_cast<std::size_t>(index), static_cast<std::size_t>(length) });
	}
	std::ranges::stable_sort(found, [](const Range& a, const Range& b) { return a.index > b.index; });
	return found;
}

std::string without_self_mentions(const std::string& text, const Json& mention) {
	std::string rest = text;
	for (const Range& range : self_mentions(text, mention)) {
		const std::size_t begin = js::slice_units(rest, range.index).size();
		const std::size_t end = js::slice_units(rest, range.index + range.length).size();
		rest.erase(begin, end - begin);
	}
	return std::string(portus::ecma_trim(rest));
}

std::optional<Event> to_event(const Json& raw) {
	std::optional<std::string> talk = talk_of(raw.at("source"));
	if (!talk) return std::nullopt;
	const std::string& type = raw.at("type").as_string();
	if (type == "leave") return Event{ EventType::leave, *std::move(talk), std::nullopt, {} };
	if (type == "memberLeft" || type == "memberJoined") return Event{ EventType::members, *std::move(talk), std::nullopt, {} };

	std::optional<std::string> reply_token = text_at(raw, "replyToken");
	if (!reply_token) return std::nullopt;
	if (type == "follow" || type == "join") return Event{ EventType::greeting, *std::move(talk), std::move(reply_token), {} };
	if (type == "postback") {
		std::optional<std::string> data = text_at(raw.at("postback"), "data");
		if (!data) return std::nullopt;
		return Event{ EventType::postback, *std::move(talk), std::move(reply_token), *std::move(data) };
	}
	const Json& message = raw.at("message");
	const std::optional<std::string> text = type == "message" && message.at("type").as_string() == "text" ? text_at(message, "text") : std::nullopt;
	if (!text) return std::nullopt;
	return Event{ EventType::text, *std::move(talk), std::move(reply_token), without_self_mentions(*text, message.at("mention")) };
}

}

std::optional<std::vector<Event>> parse_events(const Json& body) {
	if (!body.at("events").is_array()) return std::nullopt;
	std::vector<Event> events;
	for (const Json& raw : body.at("events").items()) {
		if (std::optional<Event> event = to_event(raw)) events.push_back(*std::move(event));
	}
	return events;
}

}
