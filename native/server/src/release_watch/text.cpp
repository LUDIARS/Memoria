// Domain: release-watch
#include "release_watch/text.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include <portus/text.hpp>

#include "js/utf8.hpp"

namespace memoria::server::release_watch {

namespace {

constexpr std::array<std::pair<std::string_view, std::string_view>, 6> kEntities = { {
	{ "&nbsp;", " " }, { "&amp;", "&" }, { "&lt;", "<" }, { "&gt;", ">" }, { "&quot;", "\"" }, { "&#39;", "'" },
} };

char lower(char c) {
	return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

//text の頭が word (小文字) か
bool starts_with_word(std::string_view text, std::string_view word) {
	return text.size() >= word.size() && std::ranges::equal(text.substr(0, word.size()), word, {}, lower);
}

std::string decode_entities(std::string_view text) {
	std::string out;
	for (std::size_t at = 0; at < text.size();) {
		const auto found = text[at] == '&' ? std::ranges::find_if(kEntities, [&](const auto& entity) { return text.substr(at).starts_with(entity.first); }) : kEntities.end();
		if (found == kEntities.end()) {
			out += text[at++];
		} else {
			out += found->second;
			at += found->first.size();
		}
	}
	return out;
}

///^<br\s*\/?>/i の長さ。違えば 0
std::size_t line_break_tag(std::string_view text) {
	constexpr std::string_view kStart = "<br";
	if (!starts_with_word(text, kStart)) return 0;
	std::size_t at = kStart.size();
	while (const std::size_t space = js::whitespace_at(text, at)) at += space;
	if (at < text.size() && text[at] == '/') ++at;
	return at < text.size() && text[at] == '>' ? at + 1 : 0;
}

///^<\/(p|li|h\d|div|tr)>/i の長さ。違えば 0
std::size_t block_end_tag(std::string_view text) {
	for (const std::string_view tag : { "</p>", "</li>", "</div>", "</tr>" }) {
		if (starts_with_word(text, tag)) return tag.size();
	}
	constexpr std::size_t kHeadingSize = 5;		//</h1>
	const bool is_heading = starts_with_word(text, "</h") && text.size() >= kHeadingSize && text[3] >= '0' && text[3] <= '9' && text[4] == '>';
	return is_heading ? kHeadingSize : 0;
}

//find が長さを返す所を改行にする
std::string with_line_breaks(std::string_view text, std::size_t (*find)(std::string_view)) {
	std::string out;
	for (std::size_t at = 0; at < text.size();) {
		const std::size_t length = text[at] == '<' ? find(text.substr(at)) : 0;
		out += length > 0 ? '\n' : text[at];
		at += std::max<std::size_t>(length, 1);
	}
	return out;
}

//text.replace(/<[^>]+>/g, '')
std::string without_tags(std::string_view text) {
	std::string out;
	const std::size_t last_end = text.rfind('>');
	for (std::size_t at = 0; at < text.size();) {
		const bool may_be_tag = text[at] == '<' && last_end != std::string_view::npos && at + 1 < last_end && text[at + 1] != '>';
		if (may_be_tag) {
			at = text.find('>', at + 1) + 1;
		} else {
			out += text[at++];
		}
	}
	return out;
}

}

std::string strip_html(std::string_view html) {
	const std::string lines = with_line_breaks(with_line_breaks(decode_entities(html), line_break_tag), block_end_tag);
	return close_up_lines(without_tags(lines));
}

std::string close_up_lines(std::string_view text) {
	constexpr std::size_t kMaxBreaks = 2;
	std::string out;
	std::size_t breaks = 0;
	for (const char c : text) {
		breaks = c == '\n' ? breaks + 1 : 0;
		if (breaks <= kMaxBreaks) out += c;
	}
	return std::string(portus::ecma_trim(out));
}

bool contains_word(std::string_view text, std::string_view word) {
	return !std::ranges::search(text, word, {}, lower).empty();
}

}
