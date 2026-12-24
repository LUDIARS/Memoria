// Domain: native-foundation
#pragma once
//正規表現の i と u の付いた比べ方の表 (js/pattern_case.cpp だけが使う)。どれも first の順
#include <cstddef>
#include <cstdint>
#include <iterator>

namespace memoria::server::js {

//小文字にしただけでは、同じとみなす相手とそろわない文字。delta を足した文字にそろえる
struct CaseFold {
	std::uint32_t first;
	std::uint32_t last;
	std::int32_t delta;
};
extern const CaseFold kCaseFolds[];
extern const std::size_t kCaseFoldCount;

//[\p{L}\p{N}_] に当たる文字
struct CodeRange {
	std::uint32_t first;
	std::uint32_t last;
};
extern const CodeRange kLetterRanges[];
extern const std::size_t kLetterRangeCount;

}
