// Domain: dev-throughput
#include "dev_throughput/collector.hpp"

#include <algorithm>
#include <exception>
#include <utility>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "dev_throughput/jst_day.hpp"
#include "dev_throughput/store.hpp"
#include "github/cli_token.hpp"
#include "runtime/wait.hpp"

namespace memoria::server::dev_throughput {

using portus::Json;

namespace {

constexpr std::chrono::hours kInterval{ 1 };
//遅れて push されたコミットが増えるので、今日と昨日は毎回数え直す
constexpr std::size_t kRecountedDays = 2;
constexpr const char* kDefaultOrg = "LUDIARS";
constexpr std::size_t kDaysPerBatch = 10;
constexpr std::chrono::milliseconds kStopCheck{ 200 };

std::string now_text() {
	return portus::iso_time(portus::now_ms());
}

Json or_null(const std::optional<std::string>& text) {
	return text ? Json(*text) : Json();
}

std::string join(const std::vector<std::string>& texts) {
	std::string out;
	for (const std::string& text : texts) out += (out.empty() ? "" : " / ") + text;
	return out;
}

//停止のせいの失敗なら runtime::Stopped
void add_error(std::vector<std::string>& errors, const std::string& subject, const std::exception& error, const runtime::StopFlag& stop) {
	if (runtime::is_stopped(stop)) throw runtime::Stopped{};
	errors.push_back(subject + ": " + error.what());
}

chains::Failure rate_limited(const std::exception& error) {
	return { "github-limited", true, error.what(), portus::UnitEffect::partial };
}

Json counted(std::size_t days, Json failed_days) {
	return Json::object({ { "days", days }, { "failedDays", std::move(failed_days) } });
}

}

std::chrono::milliseconds search_gap(const EnvLookup& env) {
	constexpr double kDefaultMs = 2'500;
	constexpr double kMaxMs = 60'000;
	const std::optional<double> written = portus::js_number(env("MEMORIA_GITHUB_SEARCH_GAP_MS").value_or("x"));
	return std::chrono::milliseconds(static_cast<int>(written && *written >= 0 && *written <= kMaxMs ? *written : kDefaultMs));
}

Collector::Collector(CollectorDeps deps)
	: deps_(std::move(deps)), requested_("dev-throughput", [this] { collect_quietly(); }, deps_.log),
	  hourly_("dev-throughput", [this] { if (begin()) collect_quietly(); }, deps_.log) {}

void Collector::start() {
	request();
	hourly_.schedule({ .first_delay = kInterval, .interval = kInterval });
}

void Collector::stop() {
	requested_.stop();
	hourly_.stop();
}

void Collector::request() {
	if (begin()) requested_.schedule({});
}

Json Collector::status() const {
	const std::lock_guard lock(mutex_);
	return Json::object({
		{ "running", status_.is_running }, { "lastStartedAt", or_null(status_.started_at) }, { "lastFinishedAt", or_null(status_.finished_at) }, { "lastError", or_null(status_.error) },
	});
}

bool Collector::begin() {
	const std::lock_guard lock(mutex_);
	if (status_.is_running) return false;
	status_.is_running = true;
	status_.started_at = now_text();
	return true;
}

void Collector::request(const chains::WorkPtr& work) {
	deps_.chains.run_in_background(work, [this](chains::Step& step) { return begin() ? collect_and_finish(step) : wait_for_other(step); });
}

void Collector::collect_quietly() {
	try {
		(void)deps_.chains.run_here(kCollectLane, kOnlyTarget, [this](chains::Step& step) { return collect_and_finish(step); });
	} catch (const std::exception&) {
		//理由は様子にある
	}
}

Json Collector::collect_and_finish(chains::Step& step) {
	try {
		Json data = collect(step);
		std::vector<std::string> errors;
		for (const Json& error : data.at("errors").items()) errors.push_back(error.as_string());
		finish(join(errors));
		return data;
	} catch (const runtime::Stopped&) {
		//本体が終わるときの様子は、もう誰も読まない
		if (step.is_cancelled()) finish("取り消しました");
		throw;
	} catch (const std::exception& failure) {
		finish(failure.what());
		throw;
	}
}

void Collector::finish(const std::string& error) {
	if (!error.empty()) deps_.log.warn("[dev-throughput] " + error);
	const std::lock_guard lock(mutex_);
	status_.is_running = false;
	status_.finished_at = now_text();
	status_.error = error.empty() ? std::nullopt : std::optional(error);
	is_finished_.notify_all();
}

Json Collector::wait_for_other(const chains::Step& step) {
	std::unique_lock lock(mutex_);
	while (status_.is_running) {
		if (runtime::is_stopped(step.stop())) throw runtime::Stopped{};
		is_finished_.wait_for(lock, kStopCheck);
	}
	Json errors = Json::array();
	if (status_.error) errors.push_back(*status_.error);
	return Json::object({ { "days", 0 }, { "errors", std::move(errors) } });		//数えた日は、動いていたほうのチェーンが知っている
}

Json Collector::collect(chains::Step& step) {
	const std::vector<std::string> days = recent_jst_days(portus::now_ms(), kCollectedDays);
	std::vector<std::string> errors;
	std::size_t counted_days = 0;
	(void)step.attempt({ .name = "merges", .failure = "revisor-unavailable", .effect = portus::UnitEffect::committed }, [&](chains::Step& unit) { collect_merges(days, errors, unit); });
	try {
		step.run({ .name = "github", .is_required = false, .effect = portus::UnitEffect::committed }, [&](chains::Step& github) {
			if (!token_) token_ = github::find_cli_token(deps_.env, github.stop());
			const GithubSearch search{
				.client = { .base = github::api_base(deps_.env), .token = *token_, .user_agent = "memoria-dev-throughput", .stop = github.stop() },
				.org = deps_.env("DEV_THROUGHPUT_GITHUB_ORG").value_or(kDefaultOrg),
			};
			github.run({ .name = "commits", .failure = "github-unavailable", .effect = portus::UnitEffect::committed }, [&](chains::Step& unit) { counted_days = collect_commits(search, days, errors, unit); });
			collect_code_additions(search, days, errors, github);
		});
	} catch (const chains::Failure&) {
		//上限に当たった。理由は errors にある
	}
	Json reasons = Json::array();
	for (const std::string& error : errors) reasons.push_back(error);
	return Json::object({ { "days", counted_days }, { "errors", std::move(reasons) } });
}

void Collector::collect_merges(const std::vector<std::string>& days, std::vector<std::string>& errors, chains::Step& unit) {
	try {
		const std::map<std::string, MergeCount> counts = count_merges(fetch_merged_pull_requests(deps_.env, unit.stop()), days);
		const std::string at = now_text();
		deps_.database.with([&](db::Database& db) {
			for (const std::string& day : days) save_merges(db, day, counts.at(day), at);
		});
		int merged = 0;
		for (const auto& [day, count] : counts) merged += count.total;
		unit.result(Json::object({ { "merged", merged } }));
	} catch (const std::exception& error) {
		add_error(errors, "Revisor", error, unit.stop());
		throw;
	}
}

std::size_t Collector::collect_commits(const GithubSearch& search, const std::vector<std::string>& days, std::vector<std::string>& errors, chains::Step& unit) {
	const std::vector<Day> stored = deps_.database.with([&](db::Database& db) { return list_days(db, days); });
	bool is_first = true;
	std::size_t done = 0;
	Json failed_days = Json::array();
	for (std::size_t i = 0; i < days.size(); ++i) {
		if (i >= kRecountedDays && !stored[i].commits.is_null()) continue;
		if (!std::exchange(is_first, false)) runtime::wait_for(deps_.search_gap, unit.stop());
		try {
			const double commits = count_commits(search, days[i]);
			deps_.database.with([&](db::Database& db) { save_commits(db, days[i], commits, now_text()); });
			++done;
		} catch (const std::exception& error) {
			add_error(errors, "GitHub " + days[i], error, unit.stop());
			failed_days.push_back(days[i]);
			if (dynamic_cast<const GithubRateLimitError*>(&error)) throw rate_limited(error);
		}
	}
	unit.result(counted(done, std::move(failed_days)));
	return done;
}

void Collector::collect_code_additions(const GithubSearch& search, const std::vector<std::string>& days, std::vector<std::string>& errors, chains::Step& github) {
	const AdditionsCache cache = {
		.read = [this](const std::string& repo, const std::string& sha) { return deps_.database.with([&](db::Database& db) { return read_cached_additions(db, repo, sha); }); },
		.save = [this](const std::string& repo, const std::string& sha, double additions) { deps_.database.with([&](db::Database& db) { save_cached_additions(db, repo, sha, additions); }); },
	};
	const std::vector<Day> stored = deps_.database.with([&](db::Database& db) { return list_days(db, days); });
	std::vector<std::string> wanted;
	for (std::size_t i = 0; i < days.size(); ++i) {
		if (i < kRecountedDays || stored[i].code_additions.is_null()) wanted.push_back(days[i]);
	}
	const auto pause = [&] { runtime::wait_for(deps_.search_gap, github.stop()); };
	const auto count_batch = [&](std::size_t first, std::size_t end, chains::Step& unit) {
		Json failed_days = Json::array();
		for (std::size_t i = first; i < end; ++i) {
			pause();
			try {
				const double additions = count_code_additions(search, wanted[i], cache, pause);
				deps_.database.with([&](db::Database& db) { save_code_additions(db, wanted[i], additions, now_text()); });
			} catch (const std::exception& error) {
				add_error(errors, "GitHub code " + wanted[i], error, github.stop());
				failed_days.push_back(wanted[i]);
				if (dynamic_cast<const GithubRateLimitError*>(&error)) throw rate_limited(error);
			}
		}
		const std::size_t failed = failed_days.items().size();
		if (failed == end - first) throw chains::Failure("github-unavailable", true, "どの日も数えられませんでした");
		unit.result(counted(end - first - failed, std::move(failed_days)));
	};
	for (std::size_t first = 0; first < wanted.size(); first += kDaysPerBatch) {
		const chains::Part part{ .name = "code-lines", .key = std::to_string(first / kDaysPerBatch + 1), .is_required = false, .failure = "github-unavailable", .after = first > 0 ? "code-lines" : "commits", .effect = portus::UnitEffect::committed };
		try {
			github.run(part, [&](chains::Step& unit) { count_batch(first, std::min(first + kDaysPerBatch, wanted.size()), unit); });
		} catch (const chains::Failure& failure) {
			if (failure.problem().kind == "github-limited") return;
		}
	}
}

}
