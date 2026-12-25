// Domain: ai-hub
#include "ai_hub/reply_text.hpp"

#include <cstddef>
#include <initializer_list>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/utf8.hpp"

namespace memoria::server::ai_hub {

using portus::Json;
using portus::ecma_trim;

namespace {

constexpr std::string_view kFence = "```";
constexpr std::size_t kNone = std::string_view::npos;

std::optional<Json> parsed(std::string_view text) {
	try {
		return Json::parse(text);
	} catch (const portus::JsonError&) {
		return std::nullopt;
	}
}

std::optional<Json> parsed_array(std::string_view text) {
	std::optional<Json> value = parsed(text);
	return value && value->is_array() ? value : std::nullopt;
}

//text の頭にある word の長さ。大小は区別しない。無ければ 0
std::size_t leading_word(std::string_view text, std::string_view word) {
	return portus::to_lower(text.substr(0, word.size())) == word ? word.size() : 0;
}

//最初の囲みの中。無ければ全体
std::string_view inside_fence(std::string_view text) {
	const std::size_t open = text.find(kFence);
	if (open == kNone) return text;
	std::string_view rest = text.substr(open + kFence.size());
	rest.remove_prefix(leading_word(rest, "json"));
	const std::size_t close = rest.find(kFence);
	return close == kNone ? text : ecma_trim(rest.substr(0, close));
}

//全体が 1 つの囲み (``` か ```markdown の行から ``` の行まで) なら、その中
std::string_view without_wrapper(std::string_view text) {
	if (!text.starts_with(kFence)) return text;
	std::string_view inside = text.substr(kFence.size());
	for (const std::string_view language : { "markdown", "md" }) {
		if (const std::size_t length = leading_word(inside, language)) {
			inside.remove_prefix(length);
			break;
		}
	}
	const std::size_t end = inside.rfind(kFence);
	if (end == kNone || end == 0 || end + kFence.size() != inside.size() || inside[end - 1] != '\n') return text;
	inside = inside.substr(0, end - 1);
	//開いた行の残りは空白だけ
	std::size_t start = 0;
	for (std::size_t at = 0; at < inside.size();) {
		const std::size_t space = js::whitespace_at(inside, at);
		if (space == 0) break;
		if (inside[at] == '\n') start = at + 1;
		at += space;
	}
	return start == 0 ? text : ecma_trim(inside.substr(start));
}

bool has_line_break(std::string_view text) {
	return text.contains('\r') || text.contains("\u2028") || text.contains("\u2029");
}

//"# 題名 #" の題名。見出しでなければ nullopt
std::optional<std::string_view> heading_of(std::string_view line) {
	const std::string_view trimmed = ecma_trim(line);
	if (!trimmed.starts_with('#') || js::whitespace_at(trimmed, 1) == 0) return std::nullopt;
	const std::string_view written = ecma_trim(trimmed.substr(1));
	std::string_view title = ecma_trim(written.substr(0, written.find_last_not_of('#') + 1));
	if (title.empty()) title = written.substr(0, 1);		//# だけが並ぶ題名
	return has_line_break(title) ? std::nullopt : std::optional(title);
}

//閉じ忘れや途中の改行で読めない JSON から、最後の項目の "body_md" の文字列だけを読む
std::optional<std::string> trailing_body(std::string_view text) {
	constexpr std::string_view kKey = "\"body_md\"";
	const auto skip_spaces = [](std::string_view all, std::size_t at) {
		while (const std::size_t space = js::whitespace_at(all, at)) at += space;
		return at;
	};
	if (!text.ends_with('}')) return std::nullopt;
	const std::string_view value_end = ecma_trim(text.substr(0, text.size() - 1));
	if (!value_end.ends_with('"')) return std::nullopt;
	const std::size_t last_quote = value_end.size() - 1;
	for (std::size_t key = text.find(kKey); key != kNone; key = text.find(kKey, key + 1)) {
		const std::size_t colon = skip_spaces(text, key + kKey.size());
		if (colon >= text.size() || text[colon] != ':') continue;
		const std::size_t open = skip_spaces(text, colon + 1);
		if (open >= last_quote || text[open] != '"') continue;
		const std::optional<Json> value = parsed(text.substr(open, last_quote - open + 1));
		return value ? std::optional(value->as_string()) : std::nullopt;
	}
	return std::nullopt;
}

}

std::optional<Json> find_json_array(std::string_view reply) {
	const std::string_view text = inside_fence(ecma_trim(reply));
	if (std::optional<Json> all = parsed_array(text)) return all;
	const std::size_t first = text.find('[');
	const std::size_t last = text.rfind(']');
	if (first == kNone || last == kNone || last <= first) return std::nullopt;
	return parsed_array(text.substr(first, last - first + 1));
}

Json first_json_array(std::string_view reply) {
	return find_json_array(reply).value_or(Json::array());
}

ArticleText split_article(std::string_view markdown, const std::string& fallback_title) {
	const std::string_view text = without_wrapper(ecma_trim(markdown));
	std::size_t start = 0;		//最初の、空でない行の頭
	std::size_t end = text.find('\n');
	while (end != kNone && ecma_trim(text.substr(start, end - start)).empty()) {
		start = end + 1;
		end = text.find('\n', start);
	}
	const std::optional<std::string_view> heading = heading_of(text.substr(start, end == kNone ? kNone : end - start));
	if (!heading) return { fallback_title, std::string(text) };
	const std::string_view body = end == kNone ? std::string_view() : ecma_trim(text.substr(end + 1));
	return { std::string(*heading), std::string(body.empty() ? text : body) };
}

std::optional<ArticleText> repair_article(const std::string& stored_body, const std::string& fallback_title) {
	const std::string_view text = ecma_trim(stored_body);
	if (!text.starts_with('{')) return std::nullopt;
	const std::optional<Json> written = parsed(text);
	if (!written) {
		const std::optional<std::string> body = trailing_body(text);
		return body ? std::optional(split_article(*body, fallback_title)) : std::nullopt;
	}
	const std::string& body = written->at("body_md").as_string();
	if (ecma_trim(body).empty()) return std::nullopt;
	const std::string_view title = ecma_trim(written->at("title").as_string());
	return split_article(body, title.empty() ? fallback_title : std::string(title));
}

}
