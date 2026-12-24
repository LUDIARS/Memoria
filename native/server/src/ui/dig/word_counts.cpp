// Domain: web-frontend
#include "ui/dig/word_counts.hpp"

#include <algorithm>
#include <unordered_set>

#include <lapilli/text.hpp>
#include <portus/util.hpp>

namespace memoria::server::ui::dig_screen {

namespace {

constexpr std::size_t kMinLatin = 3;
constexpr std::size_t kMaxLatin = 24;
constexpr std::size_t kMinJapanese = 2;
constexpr std::size_t kMaxJapanese = 12;
constexpr std::size_t kMaxConcreteKatakana = 6;		//長いカタカナ (アーキテクチャ) は、考え方の名前のほうが多い

const std::unordered_set<std::string_view>& common_words() {
	static const std::unordered_set<std::string_view> words = {
		"the", "and", "for", "with", "from", "that", "this", "your", "you", "our", "have", "has", "was", "were", "will",
		"what", "when", "where", "which", "who", "about", "into", "than", "then", "also", "but", "not", "are", "can",
		"use", "using", "how", "why", "etc", "its", "their", "they", "there", "here", "been", "being", "one", "two",
		"more", "most", "some", "any", "all", "out", "off", "per", "via", "new", "old", "top", "best", "vs",
		"http", "https", "www", "com", "net", "org", "jp", "html", "htm", "php", "asp",
		"について", "として", "による", "によって", "などの", "する", "して", "です", "ます", "ない", "ある", "こと",
		"もの", "よう", "これ", "それ", "ため", "など", "とは", "では", "での", "さん", "さま", "様", "記事", "ページ",
		"こちら", "そして", "しかし", "ただし", "ここ", "以下", "以上", "詳しく", "一覧", "まとめ",
	};
	return words;
}

bool is_upper(char16_t c) {
	return c >= u'A' && c <= u'Z';
}

bool is_lower(char16_t c) {
	return c >= u'a' && c <= u'z';
}

bool is_letter(char16_t c) {
	return is_upper(c) || is_lower(c);
}

bool is_digit(char16_t c) {
	return c >= u'0' && c <= u'9';
}

bool is_latin_part(char16_t c) {
	return is_letter(c) || is_digit(c) || std::u16string_view(u"_+#.-").contains(c);
}

bool is_japanese(char16_t c) {
	return (c >= u'\u3040' && c <= u'\u30ff') || (c >= u'\u4e00' && c <= u'\u9fff');
}

bool is_katakana(char16_t c) {
	return c >= u'\u30a1' && c <= u'\u30ff';
}

//is_start で始まり is_part が続く並びのうち、長さの合うものを数える。短すぎる並びは、次の文字から探し直す
struct Pattern {
	bool (*is_start)(char16_t);
	bool (*is_part)(char16_t);
	std::size_t min_length;
	std::size_t max_length;
};

void count_matches(const std::u16string& text, const Pattern& pattern, WordCounts& counts) {
	for (std::size_t at = 0; at < text.size();) {
		if (!pattern.is_start(text[at])) {
			++at;
			continue;
		}
		std::size_t end = at + 1;
		while (end < text.size() && pattern.is_part(text[end])) ++end;
		if (end - at < pattern.min_length) {
			++at;
			continue;
		}
		if (end - at <= pattern.max_length) {
			const std::string word = lapilli::text::to_utf8(std::u16string_view(text).substr(at, end - at));
			const std::string key = portus::to_lower(word);
			if (!common_words().contains(key)) counts.add(key, word, 1);
		}
		at = end;
	}
}

}

void WordCounts::add(const std::string& key, const std::string& word, int count) {
	const auto [found, added] = places_.try_emplace(key, items_.size());
	if (added) items_.push_back({ key, word, 0 });
	items_[found->second].count += count;
}

WordCounts count_words(std::string_view text) {
	const std::u16string units = lapilli::text::to_utf16(text);
	WordCounts counts;
	count_matches(units, { is_letter, is_latin_part, kMinLatin, kMaxLatin }, counts);
	count_matches(units, { is_japanese, is_japanese, kMinJapanese, kMaxJapanese }, counts);
	return counts;
}

bool has_japanese(std::string_view word) {
	return std::ranges::any_of(lapilli::text::to_utf16(word), is_japanese);
}

bool looks_concrete(std::string_view word) {
	const std::u16string units = lapilli::text::to_utf16(word);
	if (units.empty()) return false;
	if (std::ranges::any_of(units, is_digit)) return true;
	const bool has_upper = std::ranges::any_of(units, is_upper);
	if (has_upper && std::ranges::any_of(units, is_lower)) return true;
	if (units.size() >= 2 && std::ranges::all_of(units, is_upper)) return true;
	return units.size() <= kMaxConcreteKatakana && std::ranges::all_of(units, is_katakana);
}

}
