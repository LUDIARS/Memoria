// Domain: release-watch
#include "release_watch/collector.hpp"

#include <algorithm>
#include <chrono>
#include <exception>
#include <mutex>
#include <utility>

#include <portus/util.hpp>

#include "chains/side_by_side.hpp"
#include "js/local_time.hpp"
#include "js/text.hpp"
#include "release_watch/settings.hpp"
#include "release_watch/summary.hpp"

namespace memoria::server::release_watch {

using portus::Json;

namespace {

constexpr std::size_t kMaxErrorUnits = 400;
constexpr std::size_t kSourcesAtOnce = 4;
constexpr std::size_t kMostSummaries = 215;		//1 つのチェーンに入る単位の数に収める
constexpr std::chrono::minutes kMaxSummarizing{ 10 };
constexpr const char* kSummaryFailed = "（要約に失敗。 次回の巡回で再試行）";

std::vector<Release> fetch(const FetchDeps& deps, const Source& source, std::size_t limit) {
	if (source.kind == "github_releases") return fetch_github_releases(deps, source, limit);
	if (source.kind == "github_tags") return fetch_github_tags(deps, source, limit);
	return source.kind == "rss" ? fetch_feed_releases(deps, source, limit) : fetch_page_releases(deps, source, limit);
}

//key の値が text である、最後のもの。無ければ null
const Json& find_last(const Json& items, const char* key, const std::string& text) {
	static const Json kNone;
	const auto found = std::ranges::find_last_if(items.items(), [&](const Json& item) { return item.at(key).as_string() == text; });
	return found.empty() ? kNone : found.front();
}

Json or_null(const std::optional<std::string>& text) {
	return text ? Json(*text) : Json();
}

}

//1 回の巡回。調べ終えたものから DB に書くので、途中で止まっても、済んだ要約は残る
//Thread-safety: thread-safe。check を、相手ごとに別の糸から呼んでよい
class Collector::Round {
public:
	Round(db::SharedDatabase& database, const FetchDeps& deps, const std::optional<std::string>& only_source)
		: database_(database), deps_(deps), only_source_(only_source), now_ms_(portus::now_ms()), now_(portus::iso_time(now_ms_)) {
		const Json config = database_.with([this](db::Database& db) {
			previous_ = load_digest(db);
			return load_config(db);
		});
		limit_ = static_cast<std::size_t>(config.at("versionsPerSource").as_number());
		for (const Json& written : config.at("sources").items()) {
			Source source = read_source(written);
			if (written.at("enabled").as_bool() && (!only_source || source.id == *only_source)) checked_.push_back(rows_.size());
			rows_.push_back({ source, find_last(previous_.at("sources"), "sourceId", source.id) });
		}
	}

	[[nodiscard]] std::size_t size() const { return checked_.size(); }
	[[nodiscard]] chains::Part part(std::size_t index) const {
		return { .name = "source", .key = rows_[checked_[index]].source.id, .is_required = false, .failure = "source-unreachable", .effect = portus::UnitEffect::committed };
	}

	//調べる相手の index 番目。届かなければ、前に見つけた版を残して、理由を一覧に書く
	void check(std::size_t index, chains::Step& step) {
		Row& row = rows_[checked_[index]];
		const Json before = row.shown.is_null() ? Json::array() : row.shown.at("entries");
		std::string failures;
		const std::optional<std::string> problem = step.attempt(part(index), [&](chains::Step& unit) { read_entries(row, before, unit, failures); });
		const std::lock_guard lock(mutex_);
		if (problem) {
			show(row, before, js::slice_units(*problem, kMaxErrorUnits));
			++unreachable_;
		} else if (!failures.empty()) {
			show(row, row.shown.at("entries"), js::slice_units("要約失敗: " + failures, kMaxErrorUnits));
		}
		save(false);
	}

	//一覧を書き終える。数の上限で残した版があれば、日付を進めずに、毎日の巡回に続きを拾わせる。
	//LLM が失敗しているときは進める (その日のうちに何度も頼み直さない)
	[[nodiscard]] Json finish() {
		const std::lock_guard lock(mutex_);
		return save(!only_source_ && (!has_left_ || has_failed_));
	}
	[[nodiscard]] Json counts() {
		const std::lock_guard lock(mutex_);
		return Json::object({ { "sources", checked_.size() }, { "unreachable", unreachable_ }, { "summarized", summaries_ } });
	}

private:
	struct Row {
		Source source;
		Json shown;		//一覧の行。まだ無ければ null
	};

	[[nodiscard]] std::vector<Release> fetch_releases(const Source& source, const runtime::StopFlag& stop) const {
		FetchDeps deps = deps_;
		deps.stop = stop;
		try {
			return fetch(deps, source, limit_);
		} catch (const std::exception&) {
			if (runtime::is_stopped(stop)) throw runtime::Stopped{};
			throw;
		}
	}

	//前に要約した版は使い回し、新しい版だけを LLM に頼む。1 つ済むごとに書く
	void read_entries(Row& row, const Json& before, chains::Step& unit, std::string& failures) {
		const std::vector<Release> releases = fetch_releases(row.source, unit.stop());
		//要約に失敗した版は、もう一度頼む
		const auto known_in = [&](const Release& release) {
			const Json& known = find_last(before, "version", release.version);
			return known.at("summaryJa").as_string() == kSummaryFailed ? Json() : known;
		};
		//相手が同じ版を 2 つ並べることがあるので、2 つ目からは並びの番号も付ける
		const auto summary_part = [](const Release& release, const Json& entries) {
			const bool is_repeated = !find_last(entries, "version", release.version).is_null();
			return chains::Part{ .name = "summarize", .key = is_repeated ? release.version + " " + std::to_string(entries.items().size()) : release.version, .is_required = false, .failure = "llm-failed", .effect = portus::UnitEffect::committed };
		};
		const auto found = static_cast<std::size_t>(std::ranges::count_if(releases, [&](const Release& release) { return known_in(release).is_null(); }));
		unit.result(Json::object({ { "found", releases.size() }, { "new", found } }));

		const auto give_up_at = std::chrono::steady_clock::now() + kMaxSummarizing;
		Json entries = Json::array();
		for (const Release& release : releases) {
			if (Json known = known_in(release); !known.is_null()) {
				known.set("url", release.url);
				if (release.published_at) known.set("publishedAt", *release.published_at);
				entries.push_back(std::move(known));
			} else if (std::chrono::steady_clock::now() < give_up_at && take_summary()) {
				std::string summary = kSummaryFailed;
				const std::optional<std::string> problem = unit.attempt(summary_part(release, entries), [&](chains::Step& one) {
					summary = summarize(deps_.llm, row.source, release, one.stop());
					one.result(Json::object({ { "version", release.version }, { "summaryJa", summary } }));
				});
				if (problem) failures += (failures.empty() ? "" : " / ") + release.version + ": " + js::slice_units(*problem, kMaxErrorUnits);
				entries.push_back(Json::object({ { "version", release.version }, { "url", release.url }, { "publishedAt", or_null(release.published_at) }, { "summaryJa", summary }, { "summarizedAt", now_ } }));
				const std::lock_guard lock(mutex_);
				has_failed_ = has_failed_ || problem;
				show(row, with_older(entries, before), Json());
				save(false);
			}
		}
		const std::lock_guard lock(mutex_);
		show(row, entries, Json());
	}

	//1 回の巡回で頼める数を超えたら false。残りは次の巡回で頼む
	[[nodiscard]] bool take_summary() {
		const std::lock_guard lock(mutex_);
		if (summaries_ >= kMostSummaries) {
			has_left_ = true;
			return false;
		}
		++summaries_;
		return true;
	}

	//途中で止まっても、前に要約した版を失わないように、後ろへ付ける
	static Json with_older(const Json& entries, const Json& before) {
		Json out = entries;
		for (const Json& entry : before.items()) {
			if (find_last(entries, "version", entry.at("version").as_string()).is_null()) out.push_back(entry);
		}
		return out;
	}

	//鍵を持って呼ぶ
	void show(Row& row, const Json& entries, const Json& error) const {
		const Source& source = row.source;
		row.shown = Json::object({
			{ "sourceId", source.id }, { "sourceName", source.name }, { "sourceKind", source.kind }, { "url", source.url }, { "fetchedAt", now_ }, { "entries", entries }, { "error", error },
		});
	}

	//鍵を持って呼ぶ。日付は、全部を巡回し終えた日。途中や 1 つだけの更新で進めると、その日の残りの巡回が止まってしまう
	Json save(bool is_whole) const {
		Json sources = Json::array();
		for (const Row& row : rows_) if (!row.shown.is_null()) sources.push_back(row.shown);
		Json digest = Json::object({ { "date", is_whole ? Json(js::local_date(now_ms_)) : previous_.at("date") }, { "generatedAt", now_ }, { "sources", std::move(sources) } });
		database_.with([&](db::Database& db) { save_digest(db, digest); });
		return digest;
	}

	db::SharedDatabase& database_;
	const FetchDeps& deps_;
	const std::optional<std::string> only_source_;
	const std::int64_t now_ms_;
	const std::string now_;
	Json previous_;
	std::size_t limit_ = 0;
	std::vector<std::size_t> checked_;		//rows_ の中の、調べる相手

	std::mutex mutex_;
	std::vector<Row> rows_;
	std::size_t summaries_ = 0;
	std::size_t unreachable_ = 0;
	bool has_left_ = false;			//数の上限で、頼まずに残した版がある
	bool has_failed_ = false;		//要約に失敗した版がある
};

std::optional<Json> Collector::run_alone(const std::function<Json()>& body) {
	if (is_busy_.exchange(true)) return std::nullopt;
	struct Turn {
		std::atomic<bool>& is_busy;
		~Turn() { is_busy = false; }
	} const turn{ is_busy_ };
	return body();
}

std::optional<Json> Collector::refresh(const std::optional<std::string>& only_source) {
	return run_alone([&] {
		Json digest;
		(void)chains_.run_here(kLane, only_source.value_or(kEverySource), [&](chains::Step& step) { return make_digest(only_source, 1, step, digest); });
		return digest;
	});
}

void Collector::start(const std::optional<std::string>& only_source, const chains::WorkPtr& work) {
	chains_.run_in_background(work, [this, only_source](chains::Step& step) {
		Json digest;
		const std::optional<Json> counts = run_alone([&] { return make_digest(only_source, kSourcesAtOnce, step, digest); });
		if (!counts) throw chains::Failure("already-running", true, "release crawl already running");
		return *counts;
	});
}

Json Collector::make_digest(const std::optional<std::string>& only_source, std::size_t at_once, chains::Step& step, Json& digest) const {
	Round round(database_, deps_, only_source);
	for (std::size_t i = 0; i < round.size(); ++i) step.plan(round.part(i));
	chains::side_by_side(round.size(), at_once, [&](std::size_t i) { round.check(i, step); });
	digest = round.finish();
	Json data = round.counts();
	data.set("date", digest.at("date"));
	return data;
}

bool should_refresh(const Json& config, const Json& latest, std::int64_t now_ms, std::int64_t last_attempt_ms) {
	constexpr std::int64_t kRetryMs = 30 * 60 * 1000;
	const bool has_source = std::ranges::any_of(config.at("sources").items(), [](const Json& source) { return source.at("enabled").as_bool(); });
	if (!config.at("enabled").as_bool() || !has_source) return false;
	if (js::local_time(now_ms).hour < config.at("refreshHour").as_number()) return false;
	if (latest.at("date") == Json(js::local_date(now_ms))) return false;
	return now_ms - last_attempt_ms >= kRetryMs;
}

}
