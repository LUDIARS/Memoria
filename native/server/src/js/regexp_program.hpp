// Domain: native-foundation
#pragma once
//正規表現を、1 歩ずつ進める命令の並びにしたもの (regexp.hpp の中身)
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace memoria::server::js::regexp {

//UTF-16 の 1 単位の集まり
class UnitSet {
public:
	void add(char16_t first, char16_t last) { ranges_.push_back({ first, last }); }
	void add(char16_t unit) { add(unit, unit); }
	void add(const UnitSet& other);
	//\d \s \w。大文字ならその残り
	void add_named(char16_t name);
	void invert() { is_inverted_ = !is_inverted_; }
	[[nodiscard]] bool has(char16_t unit) const;

private:
	struct Range {
		char16_t first;
		char16_t last;
	};
	std::vector<Range> ranges_;
	bool is_inverted_ = false;
};

enum class Op : std::uint8_t {
	unit,				//a の文字
	set,				//sets[a] のどれか
	any,				//改行のほか
	split,				//a へ進み、だめなら b へ
	jump,				//a へ
	save,				//いまの位置を枠 a に
	line_start, line_end, word_edge, no_word_edge,
	same_as_group,		//a 番目の組と同じ文字の並び
	look, look_not,		//すぐ後ろの命令を試し、位置を戻して a へ
	matched,
	loop_start,			//loops[a] の回数を 0 に
	loop,				//もう 1 回まわるか、出るか
	loop_enter,			//まわり始める
	loop_next,			//まわり終えた
};

struct Instruction {
	Op op;
	bool is_backward = false;		//後読みの中。文を右から左へ読む
	std::uint32_t a = 0;
	std::uint32_t b = 0;
};

inline constexpr std::uint32_t kUnlimited = UINT32_MAX;

struct Loop {
	std::uint32_t min = 0;
	std::uint32_t max = kUnlimited;
	bool is_greedy = true;
	std::uint32_t count_slot = 0;		//その次の枠に、まわり始めた位置を置く
	std::uint32_t first_group = 0;		//中にある組 (まわるたびに忘れる)
	std::uint32_t end_group = 0;
	std::uint32_t head = 0;				//loop の場所
	std::uint32_t exit = 0;
};

struct Program {
	std::vector<Instruction> code;
	std::vector<UnitSet> sets;
	std::vector<Loop> loops;
	std::size_t slot_count = 0;			//組ごとに始まりと終わり、その後ろに繰り返しの枠
};

//読めなければ std::invalid_argument
[[nodiscard]] Program compile(std::string_view source);
[[nodiscard]] bool search(const Program& program, std::u16string_view text);

[[nodiscard]] std::u16string to_units(std::string_view utf8);
[[nodiscard]] bool is_word_unit(char16_t unit);

}
