// Domain: dev-throughput
#include "dev_throughput/collector.hpp"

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

}

std::chrono::milliseconds search_gap(const EnvLookup& env) {
	constexpr double kDefaultMs = 2'500;
	constexpr double kMaxMs = 60'000;
	const std::optional<double> written = portus::js_number(env("MEMORIA_GITHUB_SEARCH_GAP_MS").value_or("x"));
	return std::chrono::milliseconds(static_cast<int>(written && *written >= 0 && *written <= kMaxMs ? *written : kDefaultMs));
}

Collector::Collector(CollectorDeps deps)
	: deps_(std::move(deps)), requested_("dev-throughput", [this] { collect_and_finish(); }, deps_.log),
	  hourly_("dev-throughput", [this] { if (begin()) collect_and_finish(); }, deps_.log) {}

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

void Collector::collect_and_finish() {
	std::string error;
	try {
		error = join(collect());
	} catch (const std::exception& failure) {
		error = failure.what();
	}
	if (!error.empty()) deps_.log.warn("[dev-throughput] " + error);
	const std::lock_guard lock(mutex_);
	status_.is_running = false;
	status_.finished_at = now_text();
	status_.error = error.empty() ? std::nullopt : std::optional(error);
}

std::vector<std::string> Collector::collect() {
	const std::vector<std::string> days = recent_jst_days(portus::now_ms(), kCollectedDays);
	std::vector<std::string> errors;
	collect_merges(days, errors);
	if (!token_) token_ = github::find_cli_token(deps_.env, deps_.stop);
	const GithubSearch search{
		.client = { .base = github::api_base(deps_.env), .token = *token_, .user_agent = "memoria-dev-throughput", .stop = deps_.stop },
		.org = deps_.env("DEV_THROUGHPUT_GITHUB_ORG").value_or(kDefaultOrg),
	};
	if (collect_commits(search, days, errors)) collect_code_additions(search, days, errors);
	return errors;
}

void Collector::collect_merges(const std::vector<std::string>& days, std::vector<std::string>& errors) {
	try {
		const std::map<std::string, MergeCount> counts = count_merges(fetch_merged_pull_requests(deps_.env, deps_.stop), days);
		const std::string at = now_text();
		deps_.database.with([&](db::Database& db) {
			for (const std::string& day : days) save_merges(db, day, counts.at(day), at);
		});
	} catch (const std::exception& error) {
		add_error(errors, "Revisor", error);
	}
}

bool Collector::collect_commits(const GithubSearch& search, const std::vector<std::string>& days, std::vector<std::string>& errors) {
	const std::vector<Day> stored = deps_.database.with([&](db::Database& db) { return list_days(db, days); });
	bool is_first = true;
	for (std::size_t i = 0; i < days.size(); ++i) {
		if (i >= kRecountedDays && !stored[i].commits.is_null()) continue;
		if (!std::exchange(is_first, false)) pause();
		try {
			const double commits = count_commits(search, days[i]);
			deps_.database.with([&](db::Database& db) { save_commits(db, days[i], commits, now_text()); });
		} catch (const std::exception& error) {
			add_error(errors, "GitHub " + days[i], error);
			if (dynamic_cast<const GithubRateLimitError*>(&error)) return false;
		}
	}
	return true;
}

void Collector::collect_code_additions(const GithubSearch& search, const std::vector<std::string>& days, std::vector<std::string>& errors) {
	const AdditionsCache cache = {
		.read = [this](const std::string& repo, const std::string& sha) { return deps_.database.with([&](db::Database& db) { return read_cached_additions(db, repo, sha); }); },
		.save = [this](const std::string& repo, const std::string& sha, double additions) { deps_.database.with([&](db::Database& db) { save_cached_additions(db, repo, sha, additions); }); },
	};
	const std::vector<Day> stored = deps_.database.with([&](db::Database& db) { return list_days(db, days); });
	for (std::size_t i = 0; i < days.size(); ++i) {
		if (i >= kRecountedDays && !stored[i].code_additions.is_null()) continue;
		pause();
		try {
			const double additions = count_code_additions(search, days[i], cache, [this] { pause(); });
			deps_.database.with([&](db::Database& db) { save_code_additions(db, days[i], additions, now_text()); });
		} catch (const std::exception& error) {
			add_error(errors, "GitHub code " + days[i], error);
			if (dynamic_cast<const GithubRateLimitError*>(&error)) return;
		}
	}
}

void Collector::pause() const {
	runtime::wait_for(deps_.search_gap, deps_.stop);
}

void Collector::add_error(std::vector<std::string>& errors, const std::string& subject, const std::exception& error) const {
	if (runtime::is_stopped(deps_.stop)) throw runtime::Stopped{};
	errors.push_back(subject + ": " + error.what());
}

}
