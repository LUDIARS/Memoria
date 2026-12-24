// Domain: hub-ai-article-sharing
#pragma once
//外へ出す前の検査で読む文。文字ごとに読み、見つけた場所を JavaScript と同じ数え方 (UTF-16 の単位) で返す
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace memoria::server::outbound_check {

//検査する欄の名前と中身
using Fields = std::vector<std::pair<std::string_view, std::string_view>>;

struct Finding {
	std::string field;
	std::string_view rule;
	std::size_t index = 0;		//欄の中の場所。中身そのものは持たない
};

class ScanText {
public:
	explicit ScanText(std::string_view text);

	[[nodiscard]] std::size_t size() const { return characters_.size(); }
	//文の外なら kNone
	[[nodiscard]] char32_t at(std::size_t index) const { return index < characters_.size() ? characters_[index] : kNone; }

	//index から word が続くか。ignoring は大小を区別しない比べ方で、word は小文字で渡す
	[[nodiscard]] bool has(std::size_t index, std::u32string_view word) const;
	[[nodiscard]] bool has_ignoring_ascii_case(std::size_t index, std::u32string_view word) const;		//正規表現の i
	[[nodiscard]] bool has_ignoring_case(std::size_t index, std::u32string_view word) const;			//正規表現の i と u

	//大小をそろえた文字の並び。場所は元の文と同じ
	[[nodiscard]] const std::u32string& folded() const { return folded_; }

	//index の前にある UTF-16 の単位の数
	[[nodiscard]] std::size_t units_before(std::size_t index) const;

	static constexpr char32_t kNone = 0xFFFFFFFF;

private:
	std::u32string characters_;
	std::u32string folded_;
};

//matches_at(文, 場所) が真になる最初の場所。無ければ nullopt
template <class Matcher>
[[nodiscard]] std::optional<std::size_t> first_match(const ScanText& text, Matcher matches_at) {
	for (std::size_t index = 0; index < text.size(); ++index) {
		if (matches_at(text, index)) return index;
	}
	return std::nullopt;
}

[[nodiscard]] bool is_ascii_digit(char32_t one);
[[nodiscard]] bool is_ascii_letter(char32_t one);
[[nodiscard]] bool is_ascii_alnum(char32_t one);
//正規表現の \w
[[nodiscard]] bool is_word(char32_t one);
//正規表現の、i と u の付いた \w。ſ (長い s) と K (ケルビン) も入る
[[nodiscard]] bool is_word_ignoring_case(char32_t one);

}
