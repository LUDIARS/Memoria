// Domain: books
#include "books/names.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <set>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/ascii_integer.hpp"
#include "js/lower_case.hpp"
#include "js/utf8.hpp"

namespace memoria::server::books {

namespace {

constexpr auto npos = std::u32string_view::npos;

std::u32string characters_of(std::string_view text) {
	std::u32string out;
	out.reserve(text.size());
	for (std::size_t at = 0; at < text.size();) {
		const js::DecodedChar decoded = js::char_at(text, at);
		out += decoded.code_point;
		at += decoded.bytes;
	}
	return out;
}

std::string utf8_of(std::u32string_view text) {
	std::string out;
	for (const char32_t c : text) js::append_utf8(out, c);
	return out;
}

//全角の英数字と記号、全角の空白を半角にする
std::u32string fold_width(std::string_view text) {
	constexpr char32_t kWideFirst = 0xFF01;
	constexpr char32_t kWideLast = 0xFF5E;
	constexpr char32_t kWideOffset = 0xFEE0;
	std::u32string out = characters_of(text);
	for (char32_t& c : out) {
		if (c >= kWideFirst && c <= kWideLast) c -= kWideOffset;
		else if (c == U'\u3000') c = U' ';
	}
	return out;
}

bool is_digit(char32_t c) {
	return c >= U'0' && c <= U'9';
}

bool is_one_of(char32_t c, std::u32string_view set) {
	return set.find(c) != npos;
}

std::size_t units_of(char32_t c) {
	return c > 0xFFFF ? 2 : 1;
}

std::size_t utf16_length(std::u32string_view text) {
	std::size_t units = 0;
	for (const char32_t c : text) units += units_of(c);
	return units;
}

void drop_spaces_at_end(std::u32string_view& text) {
	while (!text.empty() && portus::is_ecma_whitespace(text.back())) text.remove_suffix(1);
}

void trim(std::u32string_view& text) {
	drop_spaces_at_end(text);
	while (!text.empty() && portus::is_ecma_whitespace(text.front())) text.remove_prefix(1);
}

//終わりの数字を most 個まで外し、外した数を返す
std::size_t drop_digits_at_end(std::u32string_view& text, std::size_t most) {
	std::size_t count = 0;
	for (; count < most && !text.empty() && is_digit(text.back()); ++count) text.remove_suffix(1);
	return count;
}

///(?:文庫|…|新版)版?\s*$/i
bool names_edition(std::u32string_view annotation) {
	static constexpr std::array<std::u32string_view, 14> kEditions = {
		U"文庫", U"新書", U"コミック", U"コミックス", U"単行本", U"電子書籍", U"kindle", U"新装版", U"改訂版", U"増補版", U"完全版", U"愛蔵版", U"普及版", U"廉価版",
	};
	static constexpr std::u32string_view kNewEdition = U"新版";
	drop_spaces_at_end(annotation);
	std::u32string text(annotation);
	for (char32_t& c : text) {
		if (c >= U'A' && c <= U'Z') c += U'a' - U'A';
	}
	const auto is_edition = [](std::u32string_view name) {
		return name.ends_with(kNewEdition) || std::ranges::any_of(kEditions, [&](std::u32string_view edition) { return name.ends_with(edition); });
	};
	const std::u32string_view name = text;
	if (is_edition(name)) return true;
	if (!name.ends_with(U'版')) return false;
	const std::u32string_view shorter = name.substr(0, name.size() - 1);
	return is_edition(shorter) || (shorter.ends_with(U'版') && shorter.substr(0, shorter.size() - 1).ends_with(U"kindle"));
}

//版だけを表す括弧の注記を空白にする。題名や副題の括弧は残す
std::u32string without_edition_notes(std::u32string_view title) {
	std::u32string out;
	for (std::size_t at = 0; at < title.size();) {
		const std::size_t end = is_one_of(title[at], U"([【") ? title.find_first_of(U")]】", at + 1) : npos;
		if (end == npos) {
			//閉じる括弧がもう無ければ、後ろの開く括弧も注記にならない
			const std::size_t next = is_one_of(title[at], U"([【") ? title.size() : at + 1;
			out += title.substr(at, next - at);
			at = next;
			continue;
		}
		if (names_edition(title.substr(at + 1, end - at - 1))) out += U' ';
		else out += title.substr(at, end + 1 - at);
		at = end + 1;
	}
	return out;
}

struct Date {
	std::string year;
	std::string month;		//無ければ空
	std::string day;
};

std::string padded(const std::string& number) {
	return number.size() < 2 ? "0" + number : number;
}

int days_in_month(int year, int month) {
	constexpr std::array<int, 12> kDays = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	const bool is_leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
	return month == 2 && is_leap ? 29 : kDays[static_cast<std::size_t>(month - 1)];
}

std::optional<std::string> joined(const Date& date) {
	constexpr int kFirstYear = 1000;
	const auto year = js::parse_ascii_integer<int>(date.year);
	if (!year || *year < kFirstYear) return std::nullopt;
	if (date.month.empty()) return date.year;
	const auto month = js::parse_ascii_integer<int>(date.month);
	if (!month || *month < 1 || *month > 12) return std::nullopt;
	std::string out = date.year + "-" + padded(date.month);
	if (date.day.empty()) return out;
	const auto day = js::parse_ascii_integer<int>(date.day);
	if (!day || *day < 1 || *day > days_in_month(*year, *month)) return std::nullopt;
	return out + "-" + padded(date.day);
}

//左から順に読む。読めなければ位置を戻す
class DateReader {
public:
	explicit DateReader(std::u32string_view text) : rest_(text) {}

	[[nodiscard]] bool is_done() const { return rest_.empty(); }
	bool skip(std::u32string_view set) {
		if (rest_.empty() || !is_one_of(rest_.front(), set)) return false;
		rest_.remove_prefix(1);
		return true;
	}
	void skip_spaces() {
		while (!rest_.empty() && portus::is_ecma_whitespace(rest_.front())) rest_.remove_prefix(1);
	}
	std::string digits(std::size_t most) {
		std::string out;
		while (out.size() < most && !rest_.empty() && is_digit(rest_.front())) {
			out += static_cast<char>(rest_.front());
			rest_.remove_prefix(1);
		}
		return out;
	}
	//空白、1〜2 桁の数、unit
	std::string number_before(std::u32string_view unit) {
		const std::u32string_view start = rest_;
		skip_spaces();
		std::string number = digits(2);
		if (!number.empty() && skip(unit)) return number;
		rest_ = start;
		return {};
	}
	//区切りの記号と、1〜2 桁の数
	std::string number_after_mark() {
		const std::u32string_view start = rest_;
		if (skip(U"-/.")) {
			if (std::string number = digits(2); !number.empty()) return number;
		}
		rest_ = start;
		return {};
	}

private:
	std::u32string_view rest_;
};

std::optional<Date> read_date(std::u32string_view text) {
	constexpr std::size_t kYearDigits = 4;
	DateReader reader(text);
	Date date;
	date.year = reader.digits(kYearDigits);
	if (date.year.size() != kYearDigits) return std::nullopt;
	if (reader.skip(U"年")) {
		date.month = reader.number_before(U"月");
		date.day = reader.number_before(U"日");
		reader.skip_spaces();
	} else if (text.size() == 8 && std::ranges::all_of(text, is_digit)) {
		date.month = reader.digits(2);
		date.day = reader.digits(2);
	} else {
		date.month = reader.number_after_mark();
		date.day = reader.number_after_mark();
	}
	return reader.is_done() ? std::optional(date) : std::nullopt;
}

//mark の後ろに役割の語だけが続いて終わっていれば、mark から外す
void drop_role(std::u32string_view& name, std::u32string_view marks) {
	static constexpr std::array<std::u32string_view, 8> kRoles = { U"著", U"訳", U"編", U"監修", U"作", U"画", U"イラスト", U"原作" };
	std::u32string_view text = name;
	drop_spaces_at_end(text);
	for (const std::u32string_view role : kRoles) {
		if (!text.ends_with(role)) continue;
		std::u32string_view before = text.substr(0, text.size() - role.size());
		drop_spaces_at_end(before);
		if (before.empty() || !is_one_of(before.back(), marks)) continue;
		name = before.substr(0, before.size() - 1);
		return;
	}
}

std::u32string single_spaced(std::u32string_view text) {
	std::u32string out;
	bool was_space = false;
	for (const char32_t c : text) {
		const bool is_space = portus::is_ecma_whitespace(c);
		if (!is_space) out += c;
		else if (!was_space) out += U' ';
		was_space = is_space;
	}
	return out;
}

//NDL の名前に付く生没年 (", 1948-") を落とす。残ると、著者の名前が合わずに新刊を取りこぼす
std::u32string_view without_lifespan(std::u32string_view name) {
	std::u32string_view text = name;
	drop_spaces_at_end(text);
	(void)drop_digits_at_end(text, 4);
	drop_spaces_at_end(text);
	if (text.empty() || text.back() != U'-') return name;
	text.remove_suffix(1);
	drop_spaces_at_end(text);
	if (drop_digits_at_end(text, 4) < 3) return name;
	drop_spaces_at_end(text);
	if (!text.empty() && is_one_of(text.back(), U",、")) text.remove_suffix(1);
	trim(text);
	return text;
}

//「姓, 名」を「姓 名」に戻す。3 つ以上に割れているものは触らない
std::u32string family_and_given(std::u32string_view name) {
	const std::size_t comma = name.find_first_of(U",、");
	if (comma == npos || comma == 0 || comma + 1 == name.size() || name.find_first_of(U",、", comma + 1) != npos) return std::u32string(name);
	std::u32string_view family = name.substr(0, comma);
	std::u32string_view given = name.substr(comma + 1);
	trim(family);
	trim(given);
	return std::u32string(family) + U' ' + std::u32string(given);
}

std::string clean_author(std::string_view raw) {
	const std::u32string folded = fold_width(raw);
	std::u32string_view name = folded;
	drop_role(name, U"/");
	drop_role(name, U",、");
	const std::u32string spaced = single_spaced(name);
	name = spaced;
	trim(name);
	return utf8_of(family_and_given(without_lifespan(name)));
}

//全体が「第 3 巻」「 12」「(4)」のような巻数か
bool is_volume(std::u32string_view text) {
	constexpr std::size_t kMostDigits = 3;
	trim(text);
	if (text.starts_with(U'(') && text.ends_with(U')')) {
		text = text.substr(1, text.size() - 2);
		return drop_digits_at_end(text, kMostDigits) > 0 && text.empty();
	}
	if (!text.empty() && is_one_of(text.back(), U"巻集")) text.remove_suffix(1);
	drop_spaces_at_end(text);
	if (drop_digits_at_end(text, kMostDigits) == 0) return false;
	drop_spaces_at_end(text);
	if (text.ends_with(U'第')) text.remove_suffix(1);
	return text.empty();
}

//巻数がいちばん長く取れるときの始まり。巻数が無ければ終わりの近く
std::size_t earliest_volume(std::u32string_view text) {
	drop_spaces_at_end(text);
	if (!text.empty() && is_one_of(text.back(), U"巻集)")) text.remove_suffix(1);
	drop_spaces_at_end(text);
	(void)drop_digits_at_end(text, 3);
	if (text.ends_with(U'(')) text.remove_suffix(1);
	drop_spaces_at_end(text);
	if (text.ends_with(U'第')) text.remove_suffix(1);
	drop_spaces_at_end(text);
	return text.size();
}

}

std::vector<std::string> split_any(std::string_view text, std::u32string_view separators) {
	std::vector<std::string> parts(1);
	for (std::size_t at = 0; at < text.size();) {
		const js::DecodedChar decoded = js::char_at(text, at);
		if (is_one_of(decoded.code_point, separators)) parts.emplace_back();
		else parts.back().append(text, at, decoded.bytes);
		at += decoded.bytes;
	}
	return parts;
}

std::string title_key(std::string_view title) {
	constexpr std::u32string_view kDecorations = U"\u30FB\uFF65・:：;；,，、。.!！?？'\"“”‘’-—―_/|~〜";
	std::u32string key = characters_of(js::to_lower_case(utf8_of(without_edition_notes(fold_width(title)))));
	std::erase_if(key, [&](char32_t c) { return portus::is_ecma_whitespace(c) || is_one_of(c, kDecorations); });
	return utf8_of(key);
}

std::optional<std::string> normalize_isbn13(std::string_view raw) {
	std::string digits;
	for (const char c : raw) {
		if (c >= '0' && c <= '9') digits += c;
		else if (c == 'x' || c == 'X') digits += 'X';
	}
	if (digits.size() == 13 && digits.find('X') == std::string::npos) return digits;
	if (digits.size() != 10) return std::nullopt;
	const std::string core = "978" + digits.substr(0, 9);
	if (core.find('X') != std::string::npos) return core + "NaN";		//Node 版もこう書く。行を比べるときに揃うように残す
	int sum = 0;
	for (std::size_t i = 0; i < core.size(); ++i) sum += (core[i] - '0') * (i % 2 == 0 ? 1 : 3);
	return core + std::to_string((10 - sum % 10) % 10);
}

std::optional<std::string> normalize_date(std::string_view raw) {
	const std::u32string folded = fold_width(raw);
	std::u32string_view text = folded;
	trim(text);
	const std::optional<Date> date = read_date(text);
	return date ? joined(*date) : std::nullopt;
}

std::string day_floor(std::string date) {
	constexpr std::size_t kYearOnly = 4;
	constexpr std::size_t kYearAndMonth = 7;
	if (date.size() == kYearOnly) date += "-01";
	if (date.size() == kYearAndMonth) date += "-01";
	return date;
}

std::vector<std::string> clean_authors(const std::vector<std::string>& raw) {
	std::vector<std::string> names;
	std::set<std::string> seen;
	for (const std::string& entry : raw) {
		for (const std::string& part : split_any(entry, U";；")) {
			std::string name = clean_author(part);
			if (!name.empty() && seen.insert(name).second) names.push_back(std::move(name));
		}
	}
	return names;
}

std::optional<std::string> guess_series(std::string_view title) {
	constexpr std::size_t kLeastUnits = 2;
	const std::u32string folded = fold_width(title);
	std::u32string_view text = folded;
	trim(text);
	std::size_t at = 0;
	std::size_t units = 0;
	for (const std::size_t earliest = earliest_volume(text); at < text.size() && (at < earliest || units < kLeastUnits); ++at) units += units_of(text[at]);
	while (at < text.size() && !is_volume(text.substr(at))) ++at;
	if (at >= text.size()) return std::nullopt;
	std::u32string_view base = text.substr(0, at);
	if (base.find_first_of(U"\n\r\u2028\u2029") != npos) return std::nullopt;
	while (!base.empty() && (portus::is_ecma_whitespace(base.back()) || is_one_of(base.back(), U":：・-"))) base.remove_suffix(1);
	trim(base);
	return utf16_length(base) >= kLeastUnits ? std::optional(utf8_of(base)) : std::nullopt;
}

}
