// Domain: native-foundation
#include "js/parse_float.hpp"

#include <cstddef>

#include <portus/text.hpp>

namespace memoria::server::js {

namespace {

std::size_t skip_digits(std::string_view text, std::size_t at) {
	while (at < text.size() && text[at] >= '0' && text[at] <= '9') ++at;
	return at;
}

std::size_t skip_sign(std::string_view text, std::size_t at) {
	return at < text.size() && (text[at] == '+' || text[at] == '-') ? at + 1 : at;
}

}

std::optional<double> parse_float(std::string_view text) {
	constexpr std::string_view kInfinity = "Infinity";
	text = portus::ecma_trim(text);
	const std::size_t start = skip_sign(text, 0);
	if (text.substr(start).starts_with(kInfinity)) return portus::js_number(text.substr(0, start + kInfinity.size()));

	std::size_t end = skip_digits(text, start);
	std::size_t digits = end - start;
	if (end < text.size() && text[end] == '.') {
		const std::size_t after = skip_digits(text, end + 1);
		digits += after - (end + 1);
		if (digits > 0) end = after;
	}
	if (digits == 0) return std::nullopt;
	if (end < text.size() && (text[end] == 'e' || text[end] == 'E')) {
		const std::size_t power = skip_sign(text, end + 1);
		if (const std::size_t after = skip_digits(text, power); after > power) end = after;
	}
	return portus::js_number(text.substr(0, end));
}

}
