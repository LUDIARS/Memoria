// Domain: native-foundation
//設定に書いた正規表現。1 行目が式、残りが当てる文
#include <stdexcept>

#include "../fuzz_input.hpp"
#include "js/regexp.hpp"
#include "js/text.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	constexpr std::size_t kMostText = 16;		//長いと、手間の上限まで回る組み合わせばかりになって遅い
	const std::string input = fuzz::utf8(data, size);
	const auto [source, text] = fuzz::halves(input);
	try {
		(void)js::RegExp(source).test(js::slice_units(text, kMostText));
	} catch (const std::invalid_argument&) {		//書き方の違う式
	} catch (const std::runtime_error&) {			//手間の掛かりすぎる組み合わせ
	}
	return 0;
}
