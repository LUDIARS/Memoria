// Domain: memo-and-diary
#pragma once
//週報の行 (weekly_reports)
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"
#include "diary/calendar.hpp"

namespace memoria::server::diary {

//行に github_summary を足したもの。無ければ null
[[nodiscard]] portus::Json find_weekly(db::Database& db, const std::string& week_start);
//"2026-01" の月の週報。古い順
[[nodiscard]] portus::Json list_weekly(db::Database& db, const std::string& month);

//summary と github は、入れたものだけを書き換える。error は、無ければ消す
struct WeeklyPatch {
	std::optional<std::string> summary;
	portus::Json github;		//{ repos, total }
	std::string status;
	std::optional<std::string> error;
};
void save_weekly(db::Database& db, const Week& week, const WeeklyPatch& patch);

void remove_weekly(db::Database& db, const std::string& week_start);

}
