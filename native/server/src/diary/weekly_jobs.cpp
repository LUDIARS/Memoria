// Domain: memo-and-diary
#include "diary/weekly_jobs.hpp"

#include <algorithm>
#include <exception>
#include <utility>

#include "db/json_row.hpp"
#include "diary/calendar.hpp"
#include "diary/github_access.hpp"
#include "diary/github_by_repo.hpp"
#include "diary/weekly_reports.hpp"
#include "diary/weekly_text.hpp"
#include "github/api_client.hpp"
#include "github/user_commits.hpp"
#include "js/text.hpp"

namespace memoria::server::diary {

using portus::Json;

namespace {

constexpr int kReplyTimeoutMs = 360'000;
constexpr std::size_t kErrorUnits = 500;

double count_between(db::Database& db, const char* sql, const DateRange& range) {
	return db::select_one(db, sql, { range.start, range.end }).at("c").as_number();
}

WeekTotals count_week(db::Database& db, const DateRange& range, const Json& days) {
	WeekTotals totals;
	for (const Json& day : days.items()) totals.work_minutes += std::max(0.0, day.at("work_minutes").as_number());
	totals.bookmarks = count_between(db, "SELECT COUNT(*) AS c FROM bookmarks WHERE date(created_at, 'localtime') BETWEEN ? AND ?", range);
	totals.visits = count_between(db, "SELECT COUNT(*) AS c FROM visit_events WHERE date(visited_at, 'localtime') BETWEEN ? AND ?", range);
	totals.local_commits = count_between(db, "SELECT COUNT(*) AS c FROM activity_events WHERE kind = 'git_commit' AND date(occurred_at, 'localtime') BETWEEN ? AND ?", range);
	totals.claude_prompts = count_between(db, "SELECT COUNT(*) AS c FROM activity_events WHERE kind = 'claude_code_prompt' AND date(occurred_at, 'localtime') BETWEEN ? AND ?", range);
	return totals;
}

//GitHub の設定が無ければ 0 件
Json commits_of_week(const DiaryDeps& deps, const DateRange& range) {
	GithubAccess access = deps.database.with([&](db::Database& db) { return github_access(db, deps.env); });
	if (access.user.empty() || access.repos.empty()) return github_by_repo(std::vector<github::Commit>{});
	try {
		return github_by_repo(github::user_commits({
			.api_base = github::api_base(deps.env), .token = std::move(access.token), .user = std::move(access.user), .repos = std::move(access.repos),
			.since = range.start + "T00:00:00Z", .until = range.end + "T23:59:59Z", .stop = deps.stop,
		}));
	} catch (const portus::FetchCancelled&) {
		throw runtime::Stopped{};
	}
}

void make_weekly(const DiaryDeps& deps, const std::string& week_start) {
	const Week week = week_of(week_start);
	const auto save = [&](const WeeklyPatch& patch) { deps.database.with([&](db::Database& db) { save_weekly(db, week, patch); }); };
	save({ .summary = std::nullopt, .github = {}, .status = "pending", .error = std::nullopt });

	Json github;
	try {
		const Json days = deps.database.with([&](db::Database& db) { return list_entries(db, week.range.start, week.range.end); });
		github = commits_of_week(deps, week.range);
		WeekTotals totals = deps.database.with([&](db::Database& db) { return count_week(db, week.range, days); });
		totals.github_commits = github.at("total").as_number();
		const std::string narrative = deps.llm.run({
			.task = llm::Task::diary_weekly, .prompt = weekly_prompt(week.range, days, github, totals), .tools = std::nullopt, .timeout_ms = kReplyTimeoutMs,
		});
		save({ .summary = weekly_report(week.range, totals, narrative), .github = github, .status = "done", .error = std::nullopt });
	} catch (const std::exception& error) {
		save({ .summary = std::nullopt, .github = github, .status = "error", .error = js::slice_units(error.what(), kErrorUnits) });
		throw;
	}
}

}

void enqueue_weekly(const DiaryDeps& deps, const std::string& week_start) {
	deps.queue.enqueue(Json::object({ { "kind", "weekly" }, { "weekStart", week_start }, { "title", week_start } }), [deps, week_start] { make_weekly(deps, week_start); });
}

std::vector<std::string> enqueue_pending_weeklies(const DiaryDeps& deps) {
	std::vector<std::string> weeks;
	deps.database.with([&](db::Database& db) {
		db.prepare("SELECT week_start FROM weekly_reports WHERE status = 'pending' ORDER BY week_start DESC").for_each([&](const auto& row) { weeks.push_back(row.column_text(0)); });
	});
	for (const std::string& week : weeks) enqueue_weekly(deps, week);
	return weeks;
}

}
