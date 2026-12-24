// Domain: native-foundation
#include "html/tag_scanner.hpp"

#include "js/utf8.hpp"

namespace memoria::server::html {

namespace {

constexpr std::string_view kCommentStart = "<!--";
constexpr std::string_view kCommentEnd = "-->";

bool is_letter(char c) {
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool is_name_char(char c) {
	return is_letter(c) || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == ':' || c == '_';
}

char char_or_end(std::string_view text, std::size_t at) {
	return at < text.size() ? text[at] : '\0';
}

//at でタグが終わるか ("/>" か ">")
bool ends_at(std::string_view text, std::size_t at) {
	return char_or_end(text, at) == '>' || (char_or_end(text, at) == '/' && char_or_end(text, at + 1) == '>');
}

//属性の並びの終わり (">" か "/>" の位置)。引用符の中の ">" は、引用符のすぐ後ろが空白かタグの終わりのときだけ飛ばす
std::size_t attributes_end(std::string_view text, std::size_t at) {
	while (at < text.size() && !ends_at(text, at)) {
		if (text[at] == '"' || text[at] == '\'') {
			const std::size_t close = text.find(text[at], at + 1);
			if (close != std::string_view::npos && (js::whitespace_at(text, close + 1) > 0 || ends_at(text, close + 1))) {
				at = close + 1;
				continue;
			}
		}
		++at;
	}
	return at < text.size() ? at : std::string_view::npos;
}

std::optional<Markup> tag_at(std::string_view text, std::size_t start) {
	Markup tag;
	tag.start = start;
	tag.closing = char_or_end(text, start + 1) == '/';
	const std::size_t name_start = start + (tag.closing ? 2 : 1);
	if (!is_letter(char_or_end(text, name_start))) return std::nullopt;
	std::size_t name_end = name_start;
	while (name_end < text.size() && is_name_char(text[name_end])) ++name_end;
	std::size_t end = name_end;
	if (js::whitespace_at(text, name_end) > 0) end = attributes_end(text, name_end);
	else if (!ends_at(text, name_end)) return std::nullopt;
	if (end == std::string_view::npos) return std::nullopt;
	tag.name = text.substr(name_start, name_end - name_start);
	tag.attributes = text.substr(name_end, end - name_end);
	tag.self_closing = text[end] == '/';
	tag.end = end + (tag.self_closing ? 2 : 1);
	return tag;
}

}

std::optional<Markup> MarkupScanner::next() {
	for (std::size_t at = text_.find('<', position_); at != std::string_view::npos; at = text_.find('<', at + 1)) {
		std::optional<Markup> found;
		if (comment_may_close_ && text_.substr(at, kCommentStart.size()) == kCommentStart) {
			const std::size_t close = text_.find(kCommentEnd, at + kCommentStart.size());
			comment_may_close_ = close != std::string_view::npos;
			if (comment_may_close_) {
				found.emplace();
				found->start = at;
				found->end = close + kCommentEnd.size();
				found->comment = true;
			}
		} else {
			found = tag_at(text_, at);
		}
		if (!found) continue;
		position_ = found->end;
		return found;
	}
	position_ = text_.size();
	return std::nullopt;
}

}
