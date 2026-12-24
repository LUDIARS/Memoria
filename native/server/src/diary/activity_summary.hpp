// Domain: memo-and-diary
#pragma once
//1 日の活動の記録 (コミット・LLM への指示など): 種類ごとの数と、時間ごとの数
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::diary {

//items は新しい順に 100 件まで。続きは /api/activity/events で取る
[[nodiscard]] portus::Json summarize_activity(db::Database& db, const std::string& date);

}
