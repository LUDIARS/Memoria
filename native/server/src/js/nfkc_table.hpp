#pragma once
//互換文字をそろえる表 (js/nfkc.cpp だけが使う)。どれも先頭の値の順
#include <cstddef>
#include <cstdint>
#include <iterator>

namespace memoria::server::js {

//first から last までの文字に delta を足すと、そろえた文字になる
struct NfkcRun {
	std::uint32_t first;
	std::uint32_t last;
	std::int32_t delta;
};
extern const NfkcRun kNfkcRuns[];
extern const std::size_t kNfkcRunCount;

//2 文字以上になるもの
struct NfkcText {
	std::uint32_t code_point;
	const char* text;
};
extern const NfkcText kNfkcTexts[];
extern const std::size_t kNfkcTextCount;

//first の直後に second が続けば、1 文字の composed になる
struct NfkcPair {
	std::uint32_t first;
	std::uint32_t second;
	std::uint32_t composed;
};
extern const NfkcPair kNfkcPairs[];
extern const std::size_t kNfkcPairCount;

}
