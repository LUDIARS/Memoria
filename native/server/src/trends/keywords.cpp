// Domain: usage-trends
#include "trends/keywords.hpp"

#include <functional>
#include <set>
#include <unordered_set>

#include "db/day_window.hpp"
#include "db/json_row.hpp"
#include "js/utf8.hpp"
#include "trends/tally.hpp"

namespace memoria::server::trends {

using portus::Json;

namespace {

constexpr std::size_t kTopWords = 30;
constexpr std::size_t kMinLatinChars = 3;
constexpr std::size_t kMinJapaneseChars = 2;

const std::unordered_set<std::string_view>& common_words() {
	static const std::unordered_set<std::string_view> words = {
		"the", "and", "for", "with", "from", "that", "this", "your", "you", "our", "have", "has", "was", "were", "will", "what", "when", "where", "which", "who",
		"about", "into", "than", "then", "also", "but", "not", "are", "can", "use", "using", "how", "why", "etc",
		"について", "として", "による", "によって", "などの", "する", "して", "です", "ます", "ない", "ある", "こと", "もの", "よう", "これ", "それ", "ため", "など", "とは", "では", "での",
		"さん", "さま", "様", "記事", "ページ", "こちら", "そして", "しかし", "ただし", "ここ", "以下", "以上",
	};
	return words;
}

//toLowerCase() のうち、英字に関わるもの。英字でない文字の大文字・小文字は、数える言葉に影響しない
std::string lower_latin(std::string_view text) {
	constexpr char32_t kKelvinSign = 0x212A;		//小文字にすると k
	constexpr char32_t kDottedCapitalI = 0x130;		//小文字にすると i と結合文字の点
	constexpr char32_t kCombiningDot = 0x307;
	std::string out;
	out.reserve(text.size());
	for (std::size_t at = 0; at < text.size();) {
		const js::DecodedChar found = js::char_at(text, at);
		if (found.code_point >= 'A' && found.code_point <= 'Z') out += static_cast<char>(found.code_point - 'A' + 'a');
		else if (found.code_point == kKelvinSign) out += 'k';
		else if (found.code_point == kDottedCapitalI) {
			out += 'i';
			js::append_utf8(out, kCombiningDot);
		} else out.append(text.substr(at, found.bytes));
		at += found.bytes;
	}
	return out;
}

bool is_latin_letter(char c) {
	return c >= 'a' && c <= 'z';
}

bool continues_latin(char c) {
	return is_latin_letter(c) || (c >= '0' && c <= '9') || c == '_' || c == '+' || c == '#' || c == '.' || c == '-';
}

bool is_japanese(char32_t c) {
	return (c >= 0x3040 && c <= 0x30FF) || (c >= 0x4E00 && c <= 0x9FFF);
}

void add_word(std::vector<std::string>& words, std::string_view word) {
	if (!common_words().contains(word)) words.emplace_back(word);
}

}

std::vector<std::string> words_in(std::string_view source) {
	const std::string text = lower_latin(source);
	std::vector<std::string> words;
	for (std::size_t at = 0; at < text.size();) {
		if (!is_latin_letter(text[at])) {
			++at;
			continue;
		}
		std::size_t end = at + 1;
		while (end < text.size() && continues_latin(text[end])) ++end;
		if (end - at >= kMinLatinChars) add_word(words, std::string_view(text).substr(at, end - at));
		at = end;
	}
	std::size_t start = 0;
	std::size_t chars = 0;
	const auto finish = [&](std::size_t end) {
		if (chars >= kMinJapaneseChars) add_word(words, std::string_view(text).substr(start, end - start));
		chars = 0;
	};
	for (std::size_t at = 0; at < text.size();) {
		const js::DecodedChar found = js::char_at(text, at);
		if (is_japanese(found.code_point)) {
			if (chars++ == 0) start = at;
		} else finish(at);
		at += found.bytes;
	}
	finish(text.size());
	return words;
}

std::vector<std::string> recent_titles(db::Database& db, double days) {
	std::vector<std::string> texts;
	for (const char* sql : {
		"SELECT title FROM page_visits WHERE last_seen_at >= datetime('now', ?)",
		"SELECT title FROM bookmarks WHERE created_at >= datetime('now', ?)",
		"SELECT query FROM dig_sessions WHERE created_at >= datetime('now', ?)",
		"SELECT term FROM dictionary_entries WHERE updated_at >= datetime('now', ?)",
	}) {
		db.prepare(sql).bind_all(db::days_ago(days)).for_each([&](const auto& row) { texts.push_back(row.column_text(0)); });
	}
	return texts;
}

Json keywords(const std::vector<std::string>& texts) {
	Tally<double> counts;
	for (const std::string& text : texts) {
		std::set<std::string> seen;
		for (std::string& word : words_in(text)) {
			if (seen.insert(word).second) counts[word] += 1;
		}
	}
	Json out = Json::array();
	for (const auto& [word, count] : counts.top(kTopWords, std::greater<>())) out.push_back(Json::object({ { "word", word }, { "count", count } }));
	return out;
}

}
