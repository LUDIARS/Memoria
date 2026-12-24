// Domain: daily-briefing
#pragma once
//アナリストの結果を 1 つにまとめて、おすすめの一覧にする
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "recommendations/analysts.hpp"

namespace memoria::server::recommendations {

//not_useful は、参考にならないと言われたものの行 (store の list_not_useful)
[[nodiscard]] std::string synthesis_prompt(const std::vector<Finding>& findings, const portus::Json& not_useful);

//[{ url, title, why, expected_value, agent_kinds, axis }]。読めない返事は空の配列。
//参考にならないと言われた URL と、Cloudflare の 502 の話 (何度断っても出てくる) は除く
[[nodiscard]] portus::Json read_recommendations(const std::string& reply, const portus::Json& not_useful);

}
