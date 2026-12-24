// Domain: native-foundation
#include "js/plain_order.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>

namespace memoria::server::js {

namespace {

//ICU の並び: 記号 → 数字 → 英字。文字コードの順だと ':' が数字より後ろになる
std::size_t letter_rank(char c) {
	constexpr std::string_view kOrder = " _-,;:!?.'\"()[]{}@*/\\&#%`^+<=>|~$0123456789abcdefghijklmnopqrstuvwxyz";
	const auto lower = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	const std::size_t at = kOrder.find(lower);
	return at == std::string_view::npos ? kOrder.size() + static_cast<unsigned char>(c) : at;
}

}

int compare_plain_text(std::string_view a, std::string_view b) {
	const std::size_t shared = std::min(a.size(), b.size());
	for (std::size_t i = 0; i < shared; ++i) {
		const std::size_t rank_a = letter_rank(a[i]);
		const std::size_t rank_b = letter_rank(b[i]);
		if (rank_a != rank_b) return rank_a < rank_b ? -1 : 1;
	}
	if (a.size() != b.size()) return a.size() < b.size() ? -1 : 1;
	//ほかが同じなら、小文字が先
	const auto [first, second] = std::ranges::mismatch(a, b);
	if (first == a.end()) return 0;
	return std::islower(static_cast<unsigned char>(*first)) != 0 ? -1 : 1;
}

}
