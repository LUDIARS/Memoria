// Domain: hub-ai-article-sharing
#include "outbound_check/adult_content.hpp"

#include <algorithm>
#include <optional>

namespace memoria::server::outbound_check {

namespace {

constexpr std::u32string_view kPhrases[] = {
	U"r18", U"r-18", U"18禁", U"成人向け", U"アダルト", U"ポルノ", U"エロゲ", U"エロ画像", U"エロ動画", U"エロ漫画", U"性的描写", U"性的行為", U"性的コンテンツ",
	U"セックス", U"性交", U"性器", U"自慰", U"淫乱", U"わいせつ", U"猥褻", U"explicit sexual", U"sexual intercourse",
};
//前後が語の切れ目のときだけ当たる
constexpr std::u32string_view kWholeWords[] = { U"porn", U"pornography", U"pornographic", U"hentai", U"nsfw" };

bool is_adult(const ScanText& text, std::size_t at) {
	if (std::ranges::any_of(kPhrases, [&](std::u32string_view phrase) { return text.has_ignoring_case(at, phrase); })) return true;
	if (at > 0 && is_word_ignoring_case(text.at(at - 1))) return false;
	return std::ranges::any_of(kWholeWords, [&](std::u32string_view word) {
		return text.has_ignoring_case(at, word) && !is_word_ignoring_case(text.at(at + word.size()));
	});
}

}

std::vector<Finding> find_adult_content(const Fields& fields) {
	std::vector<Finding> findings;
	for (const auto& [field, value] : fields) {
		const ScanText text(value);
		if (const std::optional<std::size_t> found = first_match(text, is_adult)) {
			findings.push_back({ std::string(field), rules::kExplicitAdultContent, text.units_before(*found) });
		}
	}
	return findings;
}

}
