// Domain: usage-trends
#pragma once
//日ごとの作業時間。日記を作るときに LLM が見積もった分数 (diary_entries.work_minutes) を並べる。見積もりの無い日は null
#include <cstdint>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::trends {

[[nodiscard]] portus::Json work_hours(db::Database& db, double days, std::int64_t now_ms);

}
