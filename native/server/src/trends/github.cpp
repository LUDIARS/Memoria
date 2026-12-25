// Domain: usage-trends
#include "trends/github.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <exception>
#include <unordered_map>
#include <utility>
#include <vector>

#include <portus/util.hpp>

#include "chains/side_by_side.hpp"
#include "github/api_client.hpp"
#include "github/watched_repos.hpp"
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
constexpr std::size_t kReposAtOnce = 8;
constexpr std::size_t kMostRepos = 200;		//1 つのチェーンに入る単位の数に収める
constexpr std::chrono::seconds kRepoTimeout{ 10 };
constexpr std::chrono::seconds kTotalTimeout{ 80 };

std::string either(std::string text, const std::optional<std::string>& fallback) {
	return text.empty() ? fallback.value_or("") : std::move(text);
}

Json not_configured() {
	return Json::object({ { "enabled", false }, { "reason", "github_not_configured" } });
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

std::optional<github::CommitQuery> GithubTrend::query_for(double days, std::int64_t now_ms, runtime::StopFlag stop) const {
	github::CommitQuery query;
	database_.with([&](db::Database& db) {
		const settings::Values values = settings::load(db);
		query.token = either(values.text("diary.github_token"), env_("MEMORIA_GH_TOKEN"));
		query.user = either(values.text("diary.github_user"), env_("MEMORIA_GH_USER"));
		query.repos = github::watched_repos(db);
	});
	if (query.user.empty() || query.repos.empty()) return std::nullopt;
	query.api_base = github::api_base(env_);
	query.since = portus::iso_time(now_ms - static_cast<std::int64_t>(days * kDayMs));
	query.until = portus::iso_time(now_ms);
	query.stop = std::move(stop);
	return query;
}

Json GithubTrend::read(double days) {
	if (std::optional<Json> view = recall(days)) return std::move(*view);
	const std::int64_t now = portus::now_ms();
	const std::optional<github::CommitQuery> query = query_for(days, now, stop_);
	if (!query) return not_configured();
	try {
		Json view = view_of(github::user_commits(*query), days, now);
		remember(days, view);
		return view;
	} catch (const std::exception& error) {
		return Json::object({ { "enabled", true }, { "error", error.what() }, { "total", 0 }, { "repos", Json::array() }, { "series", Json::array() } });
	}
}

Json GithubTrend::read_in_units(double days, chains::Step& step) {
	if (std::optional<Json> view = recall(days)) {
		view->set("failed", 0);
		return std::move(*view);
	}
	const std::int64_t now = portus::now_ms();
	std::optional<github::CommitQuery> query = query_for(days, now, step.stop());
	if (!query) return not_configured();
	if (query->repos.size() > kMostRepos) query->repos.resize(kMostRepos);
	const std::vector<std::string>& repos = query->repos;
	const auto part_of = [](const std::string& repo) { return chains::Part{ .name = "repo", .key = repo, .is_required = false, .failure = "github-unreachable" }; };
	for (const std::string& repo : repos) step.plan(part_of(repo));

	const auto give_up_at = std::chrono::steady_clock::now() + kTotalTimeout;
	std::vector<std::vector<github::Commit>> found(repos.size());
	std::atomic<std::size_t> failed = 0;
	chains::side_by_side(repos.size(), kReposAtOnce, [&](std::size_t i) {
		const auto count_one = [&](chains::Step& unit) {
			try {
				std::optional<std::vector<github::Commit>> commits = github::repo_commits(*query, repos[i], std::min(give_up_at, std::chrono::steady_clock::now() + kRepoTimeout));
				if (!commits) throw chains::Failure("github-refused", false, "GitHub に断られました");
				found[i] = std::move(*commits);
			} catch (const portus::FetchCancelled&) {
				throw runtime::Stopped{};
			}
			const std::vector<github::RepoCommits> counted = github::by_repo(found[i]);
			unit.result(repo_view(counted.empty() ? github::RepoCommits{ .repo = repos[i], .count = 0, .samples = {} } : counted.front()));
		};
		if (step.attempt(part_of(repos[i]), count_one)) ++failed;
	});
	const std::size_t problems = failed;
	if (problems == repos.size()) throw chains::Failure("github-unavailable", true, "GitHub のどのリポも読めませんでした");
	std::vector<github::Commit> commits;
	for (const std::vector<github::Commit>& some : found) commits.insert(commits.end(), some.begin(), some.end());
	Json view = view_of(commits, days, now);
	if (problems == 0) remember(days, view);
	view.set("failed", problems);
	return view;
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
