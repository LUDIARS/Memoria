// Domain: line-integration
#include "line_relay/messages.hpp"

#include <algorithm>
#include <cstddef>

#include "line_relay/text.hpp"

namespace memoria::server::line_relay {

using portus::Json;

namespace {

constexpr std::size_t kMaxCharacters = 2000;		//LINE の上限 (5000) より十分短く
constexpr std::size_t kMinIdLength = 16;
constexpr std::size_t kMaxIdLength = 64;
constexpr std::string_view kYes = "mm:yes:";
constexpr std::string_view kNo = "mm:no:";

std::string clipped(const std::string& text) {
	return count_characters(text) > kMaxCharacters ? first_characters(text, kMaxCharacters - 1) + "…" : text;
}

Json button(const char* label, const std::string& data) {
	return Json::object({ { "type", "action" }, { "action", Json::object({ { "type", "postback" }, { "label", label }, { "data", data }, { "displayText", label } }) } });
}

bool is_id(std::string_view text) {
	return text.size() >= kMinIdLength && text.size() <= kMaxIdLength
		&& std::ranges::all_of(text, [](char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-'; });
}

}

Json text_message(const std::string& text) {
	return Json::object({ { "type", "text" }, { "text", clipped(text) } });
}

Json confirm_message(const std::string& question, const std::string& pending_id) {
	Json message = text_message(question);
	message.set("quickReply", Json::object({ { "items", Json::array({ button("はい", std::string(kYes) + pending_id), button("やめる", std::string(kNo) + pending_id) }) } }));
	return message;
}

std::optional<ConfirmAnswer> parse_answer(std::string_view data) {
	const bool is_yes = data.starts_with(kYes);
	if (!is_yes && !data.starts_with(kNo)) return std::nullopt;
	const std::string_view id = data.substr(is_yes ? kYes.size() : kNo.size());
	return is_id(id) ? std::optional(ConfirmAnswer{ is_yes, std::string(id) }) : std::nullopt;
}

}
