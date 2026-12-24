// Domain: feed-ingestion
#include "dig/theme.hpp"

#include <algorithm>
#include <cstddef>

#include <portus/text.hpp>

#include "js/text.hpp"
#include "js/utf8.hpp"

namespace memoria::server::dig {

namespace {

constexpr std::size_t kMaxThemeUnits = 30;

//replace(/https?:\/\/\S+/g, ' ')
std::string without_urls(std::string_view text) {
	std::string out;
	for (std::size_t at = 0; at < text.size();) {
		const std::string_view rest = text.substr(at);
		const std::size_t scheme = rest.starts_with("https://") ? 8 : rest.starts_with("http://") ? 7 : 0;
		std::size_t end = at + scheme;
		while (scheme > 0 && end < text.size() && js::whitespace_at(text, end) == 0) end += js::char_at(text, end).bytes;
		if (end > at + scheme) {
			out += ' ';
			at = end;
		} else {
			out += text[at++];
		}
	}
	return out;
}

std::string_view first_sentence(std::string_view text) {
	std::size_t end = text.size();
	for (const std::string_view mark : { "\n", "。", ".", "?", "？" }) end = std::min(end, text.find(mark));
	return text.substr(0, end);
}

//「(について)(教えて)」のように、2 つの部分がどちらも省ける終わり方のうち、いちばん長く取れるもの
std::string_view without_request(std::string_view text) {
	std::size_t longest = 0;
	for (const std::string_view topic : { "", "について", "に関して" }) {
		for (const std::string_view verb : { "", "教えて", "調べて", "まとめて", "お願い", "しほしい", "してほしい" }) {
			if (text.ends_with(verb) && text.substr(0, text.size() - verb.size()).ends_with(topic)) longest = std::max(longest, topic.size() + verb.size());
		}
	}
	return text.substr(0, text.size() - longest);
}

std::string_view without_particle(std::string_view text) {
	for (const std::string_view ending : { "について", "に関して", "を調べて", "を教えて", "の話", "の件", "とは" }) {
		if (text.ends_with(ending)) return text.substr(0, text.size() - ending.size());
	}
	return text;
}

}

std::optional<std::string> derive_theme(std::string_view query) {
	const std::string text = without_urls(portus::ecma_trim(query));
	const std::string sentence = js::collapse_whitespace(first_sentence(text));
	std::string theme = js::slice_units(portus::ecma_trim(without_particle(without_request(sentence))), kMaxThemeUnits);
	if (theme.empty()) return std::nullopt;
	return theme;
}

}
