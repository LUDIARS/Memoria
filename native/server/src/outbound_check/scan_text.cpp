// Domain: hub-ai-article-sharing
#include "outbound_check/scan_text.hpp"

#include <algorithm>

#include "js/pattern_case.hpp"
#include "js/utf8.hpp"

namespace memoria::server::outbound_check {

namespace {

constexpr char32_t kLastSingleUnit = 0xFFFF;

char32_t ascii_lower(char32_t one) {
	return one >= U'A' && one <= U'Z' ? one + (U'a' - U'A') : one;
}

}

ScanText::ScanText(std::string_view text) {
	for (std::size_t at = 0; at < text.size();) {
		const js::DecodedChar found = js::char_at(text, at);
		characters_ += found.code_point;
		folded_ += found.code_point < 0x80 ? ascii_lower(found.code_point) : js::fold_case(found.code_point);
		at += found.bytes;
	}
}

bool ScanText::has(std::size_t index, std::u32string_view word) const {
	return index <= characters_.size() && std::u32string_view(characters_).substr(index).starts_with(word);
}

bool ScanText::has_ignoring_ascii_case(std::size_t index, std::u32string_view word) const {
	if (index > characters_.size() || characters_.size() - index < word.size()) return false;
	return std::ranges::equal(std::u32string_view(characters_).substr(index, word.size()), word, {}, ascii_lower);
}

bool ScanText::has_ignoring_case(std::size_t index, std::u32string_view word) const {
	return index <= folded_.size() && std::u32string_view(folded_).substr(index).starts_with(word);
}

std::size_t ScanText::units_before(std::size_t index) const {
	const std::u32string_view before = std::u32string_view(characters_).substr(0, index);
	return before.size() + static_cast<std::size_t>(std::ranges::count_if(before, [](char32_t one) { return one > kLastSingleUnit; }));
}

bool is_ascii_digit(char32_t one) {
	return one >= U'0' && one <= U'9';
}

bool is_ascii_letter(char32_t one) {
	return (one >= U'a' && one <= U'z') || (one >= U'A' && one <= U'Z');
}

bool is_ascii_alnum(char32_t one) {
	return is_ascii_digit(one) || is_ascii_letter(one);
}

bool is_word(char32_t one) {
	return is_ascii_alnum(one) || one == U'_';
}

bool is_word_ignoring_case(char32_t one) {
	constexpr char32_t kLongS = 0x17F;
	constexpr char32_t kKelvin = 0x212A;
	return is_word(one) || one == kLongS || one == kKelvin;
}

}
