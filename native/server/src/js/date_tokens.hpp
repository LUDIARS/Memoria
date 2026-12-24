// Domain: native-foundation
#pragma once
//日付の文字列を、V8 の Date.parse と同じ単位に区切る (js/date_parse.cpp だけが使う)
#include <cstddef>
#include <optional>
#include <string_view>

namespace memoria::server::js {

struct DateToken {
	enum class Kind { invalid, unknown, number, symbol, space, month, half_day, zone, time_mark, word, end };

	Kind kind = Kind::end;
	std::size_t length = 0;
	int value = 0;		//number はその数、symbol は文字の番号、month は 1〜12、half_day は足す時間、zone は時差 (時間)

	[[nodiscard]] bool is_end() const { return kind == Kind::end; }
	[[nodiscard]] bool is_number() const { return kind == Kind::number; }
	[[nodiscard]] bool is_number_of(std::size_t digits) const { return is_number() && length == digits; }
	[[nodiscard]] bool is_symbol(char symbol) const { return kind == Kind::symbol && value == symbol; }
	[[nodiscard]] bool is_sign() const { return is_symbol('+') || is_symbol('-'); }
	[[nodiscard]] bool is_z() const { return kind == Kind::zone && length == 1; }
	[[nodiscard]] int sign() const { return value == '-' ? -1 : 1; }
	//小数点の後ろの数を、ミリ秒の 3 桁にしたもの
	[[nodiscard]] int as_milliseconds() const;
};

class DateTokens {
public:
	explicit DateTokens(std::string_view text) : text_(text), next_(scan()) {}

	[[nodiscard]] const DateToken& peek() const { return next_; }
	DateToken take();
	//次がその記号なら読み飛ばす
	bool skip(char symbol);

private:
	[[nodiscard]] DateToken scan();
	[[nodiscard]] DateToken scan_number();
	[[nodiscard]] DateToken scan_word();
	void skip_parentheses();

	std::string_view text_;
	std::size_t at_ = 0;
	DateToken next_;
};

}
