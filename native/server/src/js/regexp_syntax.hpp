// Domain: native-foundation
#pragma once
//正規表現の文を読んだ木 (regexp.hpp の中身)
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "js/regexp_program.hpp"

namespace memoria::server::js::regexp {

struct Node {
	enum class Kind : std::uint8_t {
		empty, unit, set, any, line_start, line_end, word_edge, no_word_edge, same_as_group,
		sequence, choice, group, ahead, behind, repeat,
	};
	Kind kind = Kind::empty;
	char16_t unit = 0;
	UnitSet set{};
	std::uint32_t group = 0;			//group の番号 (0 は番号なし)、same_as_group の相手
	bool is_negative = false;			//ahead・behind
	std::uint32_t min = 0;				//repeat
	std::uint32_t max = 0;
	bool is_greedy = true;
	std::uint32_t first_group = 0;		//repeat の中にある組
	std::uint32_t end_group = 0;
	std::vector<Node> children{};
};

struct Syntax {
	Node root;
	std::uint32_t group_count = 0;		//全体 (0 番) を含めない
};

//読めなければ std::invalid_argument
[[nodiscard]] Syntax parse(std::string_view source);

}
