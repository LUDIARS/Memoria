// Domain: release-watch
#include "release_watch/collector.hpp"

#include <algorithm>
#include <exception>
#include <utility>

#include <portus/util.hpp>

#include "js/local_time.hpp"
#include "js/text.hpp"
#include "release_watch/settings.hpp"
#include "release_watch/summary.hpp"

namespace memoria::server::release_watch {

using portus::Json;

namespace {

constexpr std::size_t kMaxErrorUnits = 400;
constexpr const char* kSummaryFailed = "（要約に失敗。 次回の巡回で再試行）";

std::string error_text(const std::exception& error) {
	return js::slice_units(error.what(), kMaxErrorUnits);
}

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

std::optional<Json> Collector::refresh(const std::optional<std::string>& only_source) {
	if (is_busy_.exchange(true)) return std::nullopt;
	struct Turn {
		std::atomic<bool>& is_busy;
		~Turn() { is_busy = false; }
	} const turn{ is_busy_ };
	return make_digest(only_source);
}

Json Collector::make_digest(const std::optional<std::string>& only_source) const {
	const std::int64_t now_ms = portus::now_ms();
	const std::string now = portus::iso_time(now_ms);
	const auto [config, previous] = database_.with([](db::Database& db) { return std::pair(load_config(db), load_digest(db)); });
	const auto limit = static_cast<std::size_t>(config.at("versionsPerSource").as_number());
	Json sources = Json::array();
	for (const Json& written : config.at("sources").items()) {
		const Source source = read_source(written);
		const Json& before = find_last(previous.at("sources"), "sourceId", source.id);
		const bool is_skipped = !written.at("enabled").as_bool() || (only_source && source.id != *only_source);
		if (!is_skipped) sources.push_back(check_source(source, limit, before, now));
		else if (!before.is_null()) sources.push_back(before);
	}
	//日付は、全部を巡回し終えた日。1 つだけの更新で進めると、その日の残りの巡回が止まってしまう
	Json date = only_source ? previous.at("date") : Json(js::local_date(now_ms));
	Json digest = Json::object({ { "date", std::move(date) }, { "generatedAt", now }, { "sources", std::move(sources) } });
	database_.with([&](db::Database& db) { save_digest(db, digest); });
	return digest;
}

Json Collector::check_source(const Source& source, std::size_t limit, const Json& previous, const std::string& now) const {
	Json entries = previous.is_null() ? Json::array() : previous.at("entries");
	Json error;
	try {
		std::string failures;
		entries = read_entries(source, fetch(deps_, source, limit), entries, now, failures);
		if (!failures.empty()) error = js::slice_units("要約失敗: " + failures, kMaxErrorUnits);
	} catch (const std::exception& failure) {
		if (runtime::is_stopped(deps_.stop)) throw runtime::Stopped{};
		error = error_text(failure);		//前に見つけた版は画面に残す
	}
	return Json::object({
		{ "sourceId", source.id }, { "sourceName", source.name }, { "sourceKind", source.kind }, { "url", source.url }, { "fetchedAt", now }, { "entries", std::move(entries) }, { "error", std::move(error) },
	});
}

//前に要約した版は使い回し、新しい版だけを LLM に頼む
Json Collector::read_entries(const Source& source, const std::vector<Release>& releases, const Json& previous, const std::string& now, std::string& failures) const {
	Json out = Json::array();
	for (const Release& release : releases) {
		if (Json known = find_last(previous, "version", release.version); !known.is_null()) {
			known.set("url", release.url);
			if (release.published_at) known.set("publishedAt", *release.published_at);
			out.push_back(std::move(known));
			continue;
		}
		std::string summary = kSummaryFailed;
		try {
			summary = summarize(deps_.llm, source, release);
		} catch (const std::exception& error) {
			failures += (failures.empty() ? "" : " / ") + release.version + ": " + error_text(error);
		}
		out.push_back(Json::object({ { "version", release.version }, { "url", release.url }, { "publishedAt", or_null(release.published_at) }, { "summaryJa", summary }, { "summarizedAt", now } }));
	}
	return out;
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
