// Domain: line-integration
#include "line_relay/text.hpp"

#include <algorithm>

#include "js/utf8.hpp"

namespace memoria::server::line_relay {

std::size_t count_characters(std::string_view text) {
	return static_cast<std::size_t>(std::ranges::count_if(text, [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}

std::string first_characters(std::string_view text, std::size_t count) {
	std::size_t at = 0;
	for (; count > 0 && at < text.size(); --count) at += js::char_at(text, at).bytes;
	return std::string(text.substr(0, at));
}

std::string one_line(std::string_view text) {
	std::string plain(text);
	std::ranges::replace_if(plain, [](char c) { return static_cast<unsigned char>(c) < 0x20 || c == 0x7F; }, ' ');
	return js::collapse_whitespace(plain);
}

std::string_view without_leading_space(std::string_view text) {
	std::size_t at = 0;
	while (const std::size_t space = js::whitespace_at(text, at)) at += space;
	return text.substr(at);
}

}
