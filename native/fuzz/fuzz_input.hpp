// Domain: native-foundation
#pragma once
//fuzz の入口で使う、入力の読み方と、約束の確かめ方
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>

#include <portus/util.hpp>

#include "utf8_decode.hpp"

namespace memoria::fuzz {

inline std::string_view text(const std::uint8_t* data, std::size_t size) {
	return { reinterpret_cast<const char*>(data), size };		// NOLINT(cppcoreguidelines-pro-type-reinterpret-cast): 同じバイト列を、別のバイト型で見るだけ (§C2.5)
}

//読めない列を U+FFFD にした文。取りに行ったページの文は、本体でもこの形になってから届く
inline std::string utf8(const std::uint8_t* data, std::size_t size) {
	return owntracks::decode_utf8_lossy(text(data, size));
}

//assert は Release で消えるので使わない
inline void require(bool condition, const char* broken) {
	if (condition) return;
	std::fprintf(stderr, "fuzz: %s\n", broken);
	std::abort();
}

//最初の改行の前と後ろ
inline std::pair<std::string_view, std::string_view> halves(std::string_view input) {
	const std::size_t end = input.find('\n');
	if (end == std::string_view::npos) return { input, {} };
	return { input.substr(0, end), input.substr(end + 1) };
}

template <class Use>
void for_each_line(std::string_view input, Use use) {
	while (!input.empty()) {
		const auto [line, rest] = halves(input);
		use(line);
		input = rest;
	}
}

}
