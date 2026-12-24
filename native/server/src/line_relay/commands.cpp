// Domain: line-integration
#include "line_relay/commands.hpp"

#include <cstddef>
#include <initializer_list>
#include <optional>

#include "js/utf8.hpp"
#include "line_relay/text.hpp"

namespace memoria::server::line_relay {

namespace {

constexpr std::size_t kCodeDigits = 6;
constexpr char32_t kFullWidthZero = U'０';
constexpr char32_t kFullWidthNine = U'９';

std::optional<std::string_view> after(std::string_view text, std::string_view word) {
	return text.starts_with(word) ? std::optional(text.substr(word.size())) : std::nullopt;
}

//「つなぐ」の後ろ。全角の数字も受ける
std::optional<std::string> link_code(std::string_view text) {
	text = without_leading_space(text);
	std::string digits;
	while (digits.size() < kCodeDigits && !text.empty()) {
		const js::DecodedChar c = js::char_at(text, 0);
		if (c.code_point >= U'0' && c.code_point <= U'9') digits += static_cast<char>(c.code_point);
		else if (c.code_point >= kFullWidthZero && c.code_point <= kFullWidthNine) digits += static_cast<char>('0' + static_cast<int>(c.code_point - kFullWidthZero));
		else return std::nullopt;
		text.remove_prefix(c.bytes);
	}
	return digits.size() == kCodeDigits && without_leading_space(text).empty() ? std::optional(digits) : std::nullopt;
}

//word の後ろに空白を挟んで続く文。word だけなら空
std::optional<std::string> argument_of(std::string_view text, std::string_view word) {
	const std::optional<std::string_view> rest = after(text, word);
	if (!rest || (!rest->empty() && js::whitespace_at(*rest, 0) == 0)) return std::nullopt;
	return one_line(*rest);
}

}

Command parse_command(std::string_view raw) {
	const std::string_view text = without_leading_space(raw);
	if (const std::optional<std::string_view> rest = after(text, "つなぐ")) {
		if (std::optional<std::string> code = link_code(*rest)) return { CommandType::link, *std::move(code) };
	}
	for (const char* word : { "きょうのタスク", "今日のタスク" }) {
		if (const std::optional<std::string_view> rest = after(text, word); rest && without_leading_space(*rest).empty()) return { CommandType::today_tasks, {} };
	}
	if (std::optional<std::string> title = argument_of(text, "タスク")) return { CommandType::task, *std::move(title) };
	for (const char* word : { "にっき", "日記" }) {
		if (std::optional<std::string> line = argument_of(text, word)) return { CommandType::diary, *std::move(line) };
	}
	return {};
}

}
