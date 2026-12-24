// Domain: native-foundation
#include "js/sort_key.hpp"

#include <cstddef>
#include <utility>

#include "js/lower_case.hpp"
#include "js/nfkc.hpp"

namespace memoria::server::js {

std::string sort_key(std::string_view name) {
	std::string key = to_lower_case(nfkc(name));
	//カタカナ (E3 82 A1〜E3 83 B6) は、同じ並びのひらがなに 0x60 を足した位置にある
	for (std::size_t at = 0; at + 2 < key.size(); ++at) {
		const auto byte = [&](std::size_t i) { return static_cast<unsigned char>(key[at + i]); };
		if (byte(0) != 0xE3 || (byte(1) != 0x82 && byte(1) != 0x83)) continue;
		const unsigned code = ((byte(1) & 0x3Fu) << 6) | (byte(2) & 0x3Fu);
		if (code < 0xA1 || code > 0xF6) continue;
		const unsigned hiragana = code - 0x60;
		key[at + 1] = static_cast<char>(0x80 | (hiragana >> 6));
		key[at + 2] = static_cast<char>(0x80 | (hiragana & 0x3F));
	}
	return key;
}

bool sorts_before(std::string_view left, std::string_view right) {
	return std::pair(sort_key(left), left) < std::pair(sort_key(right), right);
}

}
