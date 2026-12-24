// Domain: native-foundation
#include "js/date_tokens.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <utility>

#include "js/utf8.hpp"

namespace memoria::server::js {

namespace {

using Kind = DateToken::Kind;

constexpr int kMaxDigits = 9;		//これより下の桁は捨てる
constexpr std::size_t kNameLength = 3;

struct Name {
	std::string_view text;		//頭の 3 文字
	Kind kind;
	int value;
};

constexpr std::array<Name, 27> kNames = { {
	{ "jan", Kind::month, 1 }, { "feb", Kind::month, 2 }, { "mar", Kind::month, 3 }, { "apr", Kind::month, 4 }, { "may", Kind::month, 5 }, { "jun", Kind::month, 6 },
	{ "jul", Kind::month, 7 }, { "aug", Kind::month, 8 }, { "sep", Kind::month, 9 }, { "oct", Kind::month, 10 }, { "nov", Kind::month, 11 }, { "dec", Kind::month, 12 },
	{ "am", Kind::half_day, 0 }, { "pm", Kind::half_day, 12 }, { "ut", Kind::zone, 0 }, { "utc", Kind::zone, 0 }, { "z", Kind::zone, 0 }, { "gmt", Kind::zone, 0 },
	{ "cdt", Kind::zone, -5 }, { "cst", Kind::zone, -6 }, { "edt", Kind::zone, -4 }, { "est", Kind::zone, -5 }, { "mdt", Kind::zone, -6 }, { "mst", Kind::zone, -7 },
	{ "pdt", Kind::zone, -7 }, { "pst", Kind::zone, -8 }, { "t", Kind::time_mark, 0 },
} };

bool is_digit(char c) {
	return c >= '0' && c <= '9';
}

bool is_word_char(char c) {
	return static_cast<unsigned char>(c) >= 'A';
}

}

int DateToken::as_milliseconds() const {
	int digits = static_cast<int>(std::min<std::size_t>(length, kMaxDigits));
	int milliseconds = value;
	for (; digits < 3; ++digits) milliseconds *= 10;
	for (; digits > 3; --digits) milliseconds /= 10;
	return milliseconds;
}

DateToken DateTokens::take() {
	return std::exchange(next_, scan());
}

bool DateTokens::skip(char symbol) {
	if (!next_.is_symbol(symbol)) return false;
	next_ = scan();
	return true;
}

DateToken DateTokens::scan() {
	if (at_ >= text_.size()) return {};
	const char c = text_[at_];
	if (is_digit(c)) return scan_number();
	if (std::string_view(":-+.)").find(c) != std::string_view::npos) {
		++at_;
		return { Kind::symbol, 1, c };
	}
	if (const std::size_t space = whitespace_at(text_, at_)) {
		at_ += space;
		return { Kind::space, 1, 0 };
	}
	if (is_word_char(c)) return scan_word();
	if (c == '(') skip_parentheses();
	else ++at_;
	return { Kind::unknown, 1, 0 };
}

DateToken DateTokens::scan_number() {
	const std::size_t start = at_;
	while (at_ < text_.size() && text_[at_] == '0') ++at_;
	int value = 0;
	for (int digits = 0; at_ < text_.size() && is_digit(text_[at_]); ++at_, ++digits) {
		if (digits < kMaxDigits) value = value * 10 + (text_[at_] - '0');
	}
	return { Kind::number, at_ - start, value };
}

DateToken DateTokens::scan_word() {
	const std::size_t start = at_;
	std::string head;
	while (at_ < text_.size() && is_word_char(text_[at_]) && whitespace_at(text_, at_) == 0) {
		if (head.size() < kNameLength) head += static_cast<char>(text_[at_] | 0x20);
		at_ += char_at(text_, at_).bytes;
	}
	const std::size_t length = at_ - start;
	for (const Name& name : kNames) {
		//3 文字より長く書いてよいのは月だけ ("September")
		if (head == name.text && (length <= kNameLength || name.kind == Kind::month)) return { name.kind, length, name.value };
	}
	return { Kind::word, length, 0 };
}

void DateTokens::skip_parentheses() {
	int depth = 0;
	do {
		if (text_[at_] == '(') ++depth;
		else if (text_[at_] == ')') --depth;
		++at_;
	} while (depth > 0 && at_ < text_.size());
}

}
