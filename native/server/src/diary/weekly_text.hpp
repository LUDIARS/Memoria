// Domain: memo-and-diary
#pragma once
//週報の依頼文と、できあがりの文。数は LLM に書かせず、ここで頭に付ける
#include <string>

#include <portus/json.hpp>

#include "diary/calendar.hpp"

namespace memoria::server::diary {

struct WeekTotals {
	double work_minutes = 0;		//日記の見積もりの合計
	double bookmarks = 0;
	double visits = 0;
	double github_commits = 0;		//GitHub に聞いた数
	double local_commits = 0;		//手元のコミットのたびの記録
	double claude_prompts = 0;
};

//days は list_entries の並び、github は { repos, total }
[[nodiscard]] std::string weekly_prompt(const DateRange& week, const portus::Json& days, const portus::Json& github, const WeekTotals& totals);

[[nodiscard]] std::string weekly_report(const DateRange& week, const WeekTotals& totals, const std::string& narrative);

}
