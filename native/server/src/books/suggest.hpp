// Domain: books
#pragma once
//薦める本を作る (server/books/suggest.ts)。LLM の提案・楽天の売れ筋・Google Books の高評価の 3 つを合わせる
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "books/lookup.hpp"
#include "books/suggestions.hpp"
#include "db/shared_database.hpp"

namespace memoria::server::books {

//持っている本・もう薦めない本・重なりを除いて、点の高い順に limit 冊まで。同じ本は、点のいちばん高い根拠を残す
[[nodiscard]] std::vector<Draft> best_drafts(const std::vector<Draft>& drafts, const std::set<std::string>& owned, const std::set<std::string>& blocked, std::size_t limit);

//作り直して書く。どの根拠も失敗して 1 冊も無いときは、前の一覧を残す。{ suggestions, generatedAt, errors, byOrigin }
[[nodiscard]] portus::Json make_suggestions(db::SharedDatabase& database, const LookupDeps& deps, std::int64_t now_ms);

}
