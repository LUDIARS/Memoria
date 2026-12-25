// Domain: native-foundation
//ページの文字コード。頭の 1 バイトで名前を選ぶ
#include <array>

#include "../fuzz_input.hpp"
#include "charset/decode.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	constexpr std::array kLabels{ "utf-8", "shift_jis", "euc-jp", "iso-2022-jp", "utf-16le", "utf-16be", "windows-1252", "iso-8859-1" };
	if (size == 0) return 0;
	const auto text = charset::decode(fuzz::text(data + 1, size - 1), kLabels.at(data[0] % kLabels.size()));
	if (text) fuzz::require(portus::utf8_valid(*text), "UTF-8 でない文になった");
	return 0;
}
