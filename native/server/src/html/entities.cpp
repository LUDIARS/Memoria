// Domain: native-foundation
#include "html/entities.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>

#include "html/entity_table.hpp"
#include "js/utf8.hpp"

namespace memoria::server::html {

namespace {

//Windows-1252 のつもりで書かれた番号 (&#128;〜&#159;)。0 は元の番号のまま
constexpr char32_t kWindowsCodes[32] = {
	0x20AC, 0, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0, 0x017D, 0,
	0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0, 0x017E, 0x0178,
};
constexpr char32_t kTooLarge = 0x110000;

struct Decoded {
	std::string text;
	std::size_t length = 0;		//読んだバイト数 ("&" から)
};

const Entity* find(const Entity* table, std::size_t count, std::string_view name) {
	const Entity* end = table + count;
	const Entity* found = std::lower_bound(table, end, name, [](const Entity& entity, std::string_view wanted) { return entity.name < wanted; });
	return found != end && found->name == name ? found : nullptr;
}

bool is_name_char(char c) {
	return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

int digit_value(char c, bool hex) {
	if (c >= '0' && c <= '9') return c - '0';
	if (hex && c >= 'a' && c <= 'f') return c - 'a' + 10;
	if (hex && c >= 'A' && c <= 'F') return c - 'A' + 10;
	return -1;
}

//rest は "&#" から
std::optional<Decoded> decode_number(std::string_view rest) {
	const bool hex = rest.size() > 2 && (rest[2] == 'x' || rest[2] == 'X');
	const std::size_t start = hex ? 3 : 2;
	std::size_t at = start;
	char32_t value = 0;
	for (; at < rest.size(); ++at) {
		const int digit = digit_value(rest[at], hex);
		if (digit < 0) break;
		value = std::min<char32_t>(value * (hex ? 16 : 10) + static_cast<char32_t>(digit), kTooLarge);
	}
	if (at == start) return std::nullopt;
	if (value == 0) value = kTooLarge;
	if (value >= 0x80 && value < 0xA0 && kWindowsCodes[value - 0x80] != 0) value = kWindowsCodes[value - 0x80];
	Decoded out;
	js::append_utf8(out.text, value);
	out.length = at < rest.size() && rest[at] == ';' ? at + 1 : at;
	return out;
}

//rest は "&" から
std::optional<Decoded> decode_name(std::string_view rest) {
	constexpr std::size_t kLongestLegacyName = 6;
	std::size_t end = 1;
	while (end < rest.size() && is_name_char(rest[end])) ++end;
	const std::string_view name = rest.substr(1, end - 1);
	if (end < rest.size() && rest[end] == ';') {
		if (const Entity* entity = find(kEntities, kEntityCount, name)) return Decoded{ std::string(entity->text), end + 1 };
	}
	for (std::size_t length = std::min(name.size(), kLongestLegacyName); length > 0; --length) {
		if (const Entity* entity = find(kLegacyEntities, kLegacyEntityCount, name.substr(0, length))) return Decoded{ std::string(entity->text), length + 1 };
	}
	return std::nullopt;
}

}

std::string decode_entities(std::string_view text) {
	std::string out;
	std::size_t at = 0;
	while (at < text.size()) {
		const std::size_t mark = text.find('&', at);
		out.append(text.substr(at, mark - at));
		if (mark == std::string_view::npos) break;
		const std::string_view rest = text.substr(mark);
		const std::optional<Decoded> decoded = rest.size() > 1 && rest[1] == '#' ? decode_number(rest) : decode_name(rest);
		out += decoded ? decoded->text : "&";
		at = mark + (decoded ? decoded->length : 1);
	}
	return out;
}

}
