// Domain: llm-observatory
#pragma once
//使用量の画面の中身 (server/llm-usage/dashboard.ts)
#include <cstdint>

#include <portus/json.hpp>

#include "config.hpp"
#include "db/schema/schema.hpp"
#include "llm_usage/jst_calendar.hpp"

namespace memoria::server::llm_usage {

//today から methodology まで。料金の分からない返事は 0 ドルとせず、別に数える
[[nodiscard]] portus::Json dashboard(db::Database& db, const Period& period, const EnvLookup& env, std::int64_t now_ms);

//from_date からの週ごとの合計。新しい順に 14 週
[[nodiscard]] portus::Json weekly_trend(db::Database& db, const std::string& from_date);
//"2026-W01" (ISO の週)
[[nodiscard]] std::string iso_week(const std::string& date);

}
