// Domain: concordia-integration
#pragma once
//ルールの育ち方 (Lapilli packages/blackbox の lifecycle.ts)。回数を足し、次の状態を決めるのはここだけ
#include <cstdint>

#include "blackbox/rules.hpp"

namespace memoria::server::blackbox {

inline constexpr std::int64_t kApprovalsToGraduate = 3;		//人の OK がこの数で、試し → 卒業

//使ってよいルールか (試しと卒業)
[[nodiscard]] bool is_live(RuleState state);

//候補を LLM などの答えと突き合わせた結果。取り消すときは負の数を渡す。候補でなければ何もせず false
[[nodiscard]] bool count_shadow(Rule& rule, std::int64_t agreements, std::int64_t conflicts);

//人の OK / NG
void count_verdict(Rule& rule, bool is_ok);

}
