#pragma once
//週報の行 (weekly_reports)
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::diary {

//行に github_summary を足したもの。無ければ null
[[nodiscard]] portus::Json find_weekly(db::Database& db, const std::string& week_start);
//"2026-01" の月の週報。古い順
[[nodiscard]] portus::Json list_weekly(db::Database& db, const std::string& month);
void remove_weekly(db::Database& db, const std::string& week_start);

}
