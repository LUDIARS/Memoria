// Domain: native-foundation
#include "js/pattern_case.hpp"

#include <algorithm>
#include <span>

#include "js/lower_case.hpp"
#include "js/pattern_case_table.hpp"

namespace memoria::server::js {

namespace {

//code_point を含む行。無ければ nullptr
template <class Run>
const Run* find_run(std::span<const Run> runs, char32_t code_point) {
	const auto run = std::ranges::lower_bound(runs, code_point, {}, [](const Run& one) { return static_cast<char32_t>(one.last); });
	return run != runs.end() && code_point >= run->first ? &*run : nullptr;
}

}

char32_t fold_case(char32_t code_point) {
	const CaseFold* const fold = find_run(std::span(kCaseFolds, kCaseFoldCount), code_point);
	return fold ? static_cast<char32_t>(static_cast<std::int64_t>(code_point) + fold->delta) : to_lower_case(code_point);
}

bool is_letter_or_digit(char32_t code_point) {
	return find_run(std::span(kLetterRanges, kLetterRangeCount), code_point) != nullptr;
}

}
