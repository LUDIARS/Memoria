#include "trends/github.hpp"

#include <exception>
#include <unordered_map>
#include <utility>
#include <vector>

#include <portus/util.hpp>

#include "github/api_client.hpp"
#include "github/user_commits.hpp"
#include "js/local_time.hpp"
#include "settings/store.hpp"
#include "trends/day_series.hpp"

namespace memoria::server::trends {

using portus::Json;

namespace {

constexpr std::int64_t kRememberMs = 5 * 60'000;
constexpr std::size_t kMaxRemembered = 32;
constexpr double kDayMs = 86'400'000;
constexpr std::size_t kDateLength = 10;		//"2026-01-02"

std::string either(std::string text, const std::optional<std::string>& fallback) {
	return text.empty() ? fallback.value_or("") : std::move(text);
}

//作業一覧 (repo_watch) に登録した GitHub のリポ
std::vector<std::string> watched_repos(db::Database& db) {
	std::vector<std::string> repos;
	db.prepare("SELECT owner, name FROM repo_watch WHERE provider = 'github' ORDER BY sort_order ASC, id ASC")
		.for_each([&](const auto& row) { repos.push_back(row.column_text(0) + "/" + row.column_text(1)); });
	return repos;
}

Json repo_view(const github::RepoCommits& repo) {
	Json samples = Json::array();
	for (const github::Commit& commit : repo.samples) samples.push_back(Json::object({ { "sha", commit.sha }, { "message", commit.message } }));
	return Json::object({ { "repo", repo.repo }, { "count", repo.count }, { "samples", std::move(samples) } });
}

Json view_of(const std::vector<github::Commit>& commits, double days, std::int64_t now_ms) {
	std::unordered_map<std::string, std::size_t> by_day;
	for (const github::Commit& commit : commits) ++by_day[commit.created_at.substr(0, kDateLength)];
	Json repos = Json::array();
	for (const github::RepoCommits& repo : github::by_repo(commits)) repos.push_back(repo_view(repo));
	Json series = Json::array();
	for (const int offset : day_offsets(days, now_ms)) {
		//コミットの時刻に合わせて、UTC の日付で数える
		const std::string day = portus::iso_time(js::shift_local_days(now_ms, offset)).substr(0, kDateLength);
		const auto found = by_day.find(day);
		series.push_back(Json::object({ { "date", day }, { "count", found == by_day.end() ? 0 : found->second } }));
	}
	return Json::object({ { "enabled", true }, { "total", commits.size() }, { "repos", std::move(repos) }, { "series", std::move(series) } });
}

}

GithubTrend::GithubTrend(db::SharedDatabase& database, EnvLookup env, runtime::StopFlag stop) : database_(database), env_(std::move(env)), stop_(std::move(stop)) {}

Json GithubTrend::read(double days) {
	if (std::optional<Json> view = recall(days)) return std::move(*view);
	const std::int64_t now = portus::now_ms();
	github::CommitQuery query;
	database_.with([&](db::Database& db) {
		const settings::Values values = settings::load(db);
		query.token = either(values.text("diary.github_token"), env_("MEMORIA_GH_TOKEN"));
		query.user = either(values.text("diary.github_user"), env_("MEMORIA_GH_USER"));
		query.repos = watched_repos(db);
	});
	if (query.user.empty() || query.repos.empty()) return Json::object({ { "enabled", false }, { "reason", "github_not_configured" } });
	query.api_base = github::api_base(env_);
	query.since = portus::iso_time(now - static_cast<std::int64_t>(days * kDayMs));
	query.until = portus::iso_time(now);
	query.stop = stop_;
	try {
		Json view = view_of(github::user_commits(query), days, now);
		remember(days, view);
		return view;
	} catch (const std::exception& error) {
		return Json::object({ { "enabled", true }, { "error", error.what() }, { "total", 0 }, { "repos", Json::array() }, { "series", Json::array() } });
	}
}

std::optional<Json> GithubTrend::recall(double days) {
	const std::lock_guard lock(mutex_);
	const auto found = remembered_.find(days);
	if (found == remembered_.end() || portus::now_ms() - found->second.at_ms >= kRememberMs) return std::nullopt;
	return found->second.view;
}

void GithubTrend::remember(double days, const Json& view) {
	const std::lock_guard lock(mutex_);
	if (remembered_.size() >= kMaxRemembered && !remembered_.contains(days)) remembered_.clear();
	remembered_[days] = { portus::now_ms(), view };
}

}
