// Domain: memo-and-diary
#include "diary/weekly_jobs.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <future>
#include <optional>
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

const chains::Part kMaterials{ .name = "materials" };
const chains::Part kWeekTotals{ .name = "week-totals", .failure = "storage-failed" };
const chains::Part kGithubCommits{ .name = "github-commits", .failure = "github-unavailable" };
const chains::Part kNarrative{ .name = "narrative", .failure = "llm-failed", .after = "materials", .effect = portus::UnitEffect::committed };

//GitHub の設定が無ければ 0 件
std::vector<github::Commit> commits_of_week(const DiaryDeps& deps, const DateRange& range, const runtime::StopFlag& stop) {
	GithubAccess access = deps.database.with([&](db::Database& db) { return github_access(db, deps.env); });
	if (access.user.empty() || access.repos.empty()) return {};
	try {
		return github::user_commits({
			.api_base = github::api_base(deps.env), .token = std::move(access.token), .user = std::move(access.user), .repos = std::move(access.repos),
			.since = range.start + "T00:00:00Z", .until = range.end + "T23:59:59Z", .stop = stop,
		});
	} catch (const portus::FetchCancelled&) {
		throw runtime::Stopped{};
	}
}

struct WeekMaterials {
	Json days;
	WeekTotals totals;
	Json github = github_by_repo(std::vector<github::Commit>{});
	std::string missing;		//GitHub に届かなかったときの断り書き
};

WeekMaterials collect(const DiaryDeps& deps, const DateRange& range, chains::Step& step) {
	WeekMaterials out;
	std::future<void> commits = std::async(std::launch::async, [&] {
		const auto problem = step.attempt(kGithubCommits, [&](chains::Step& unit) {
			out.github = github_by_repo(commits_of_week(deps, range, unit.stop()));
			unit.result(Json::object({ { "commits", out.github.at("total") } }));
		});
		if (problem) out.missing = "\n\n(GitHub に届かなかったので、コミットは数えていません)";
	});
	step.run(kWeekTotals, [&](chains::Step& unit) {
		deps.database.with([&](db::Database& db) {
			out.days = list_entries(db, range.start, range.end);
			out.totals = count_week(db, range, out.days);
		});
		unit.result(Json::object({
			{ "days", out.days.items().size() }, { "workMinutes", std::llround(out.totals.work_minutes) }, { "bookmarks", out.totals.bookmarks }, { "visits", out.totals.visits },
		}));
	});
	commits.get();
	out.totals.github_commits = out.github.at("total").as_number();
	return out;
}

Json make_weekly(const DiaryDeps& deps, const std::string& week_start, chains::Step& step) {
	const Week week = week_of(week_start);
	const auto save = [&](const WeeklyPatch& patch) { deps.database.with([&](db::Database& db) { save_weekly(db, week, patch); }); };
	const Json before = deps.database.with([&](db::Database& db) { return find_weekly(db, week.range.start); });
	save({ .summary = std::nullopt, .github = {}, .status = "pending", .error = std::nullopt });

	WeekMaterials materials;
	try {
		step.plan(kNarrative);
		step.run(kMaterials, [&](chains::Step& unit) { materials = collect(deps, week.range, unit); });
		const std::string summary = step.run(kNarrative, [&](chains::Step& unit) {
			const std::string narrative = deps.llm.run({
				.task = llm::Task::diary_weekly, .prompt = weekly_prompt(week.range, materials.days, materials.github, materials.totals), .tools = {}, .timeout_ms = kReplyTimeoutMs, .stop = unit.stop(),
			});
			std::string report = weekly_report(week.range, materials.totals, narrative) + materials.missing;
			save({ .summary = report, .github = materials.github, .status = "done", .error = std::nullopt });
			unit.result(Json::object({ { "summary", report } }));
			return report;
		});
		return Json::object({ { "weekStart", week.range.start }, { "weekEnd", week.range.end }, { "summary", summary } });
	} catch (const std::exception& error) {
		save({ .summary = std::nullopt, .github = materials.days.is_null() ? Json() : materials.github, .status = "error", .error = js::slice_units(error.what(), kErrorUnits) });
		throw;
	} catch (const runtime::Stopped&) {
		//次の起動で積み直さないように、「作成中」のままにしない。前に書き上がっていた週報は、そのまま読めるように戻す
		if (step.is_cancelled()) {
			const bool was_done = before.at("status").as_string() == "done";
			save({ .summary = std::nullopt, .github = {}, .status = was_done ? "done" : "error", .error = was_done ? std::nullopt : std::optional<std::string>("作成を取り消しました") });
		}
		throw;
	}
}

}

void enqueue_weekly(const DiaryDeps& deps, const std::string& week_start) {
	enqueue_weekly(deps, week_start, deps.chains.open(kWeeklyLane, week_of(week_start).range.start));
}

void enqueue_weekly(const DiaryDeps& deps, const std::string& week_start, const chains::WorkPtr& work) {
	deps.queue.enqueue(Json::object({ { "kind", "weekly" }, { "weekStart", week_start }, { "title", week_start } }), [deps, week_start, work] {
		work->run([&](chains::Step& step) { return make_weekly(deps, week_start, step); });
	});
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
