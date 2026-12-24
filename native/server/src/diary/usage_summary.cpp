// Domain: memo-and-diary
#include "diary/usage_summary.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <utility>
#include <vector>

#include <lapilli/js_math.hpp>
#include <portus/text.hpp>

#include "db/json_row.hpp"
#include "diary/values.hpp"

namespace memoria::server::diary {

using portus::Json;

namespace {

constexpr double kMinAppSeconds = 30;		//これより短いものは、たまたま前に出ただけとみなす
constexpr std::size_t kTopApps = 15;
constexpr const char* kUnknownKind = "unknown";

double minutes(const Json& seconds) {
	return lapilli::js_math::js_round(seconds.as_number() / 60);
}

//name?.trim() || fallback
std::string name_or(const Json& name, const std::string& fallback) {
	const std::string_view trimmed = portus::ecma_trim(name.as_string());
	return trimmed.empty() ? fallback : std::string(trimmed);
}

//input_active (手を動かしていたか) の列は、どのスキーマも作っていない。持っている DB もあるかもしれないので、確かめて使う
bool records_input(db::Database& db) {
	return db.prepare("SELECT 1 FROM pragma_table_info('app_samples') WHERE name = 'input_active'").first([](const auto&) { return true; }).value_or(false);
}

struct KindTotal {
	std::string kind;
	double minutes = 0;
	double active_minutes = 0;
};

}

Json summarize_apps(db::Database& db, const std::string& date) {
	const bool has_input = records_input(db);
	const std::string active_seconds = has_input ? "CASE WHEN s.input_active = 1 THEN s.sample_interval_sec ELSE 0 END" : "0";
	const auto active_or_unknown = [has_input](double active) { return has_input ? Json(active) : Json(); };
	const Json rows = db::select_all(db, (R"sql(
		SELECT
		  s.process_name,
		  app.name        AS name,
		  app.kind        AS kind,
		  app.icon_url    AS icon_url,
		  CAST(COALESCE(SUM(s.sample_interval_sec), 0) AS INTEGER) AS total_sec,
		  CAST(COALESCE(SUM()sql" + active_seconds + R"sql(), 0) AS INTEGER) AS active_sec
		FROM app_samples s
		LEFT JOIN applications app ON app.process_name = s.process_name
		WHERE date(s.sampled_at, 'localtime') = ?
		GROUP BY s.process_name, app.name, app.kind, app.icon_url
		ORDER BY total_sec DESC
		LIMIT 50)sql").c_str(), { date });
	KindTotal all;
	std::vector<KindTotal> kinds;
	Json top = Json::array();
	for (const Json& row : rows.items()) {
		const double spent = minutes(row.at("total_sec"));
		const double active = minutes(row.at("active_sec"));
		if (row.at("total_sec").as_number() < kMinAppSeconds || spent < 1) continue;
		const Json kind = or_null(row.at("kind"));
		const std::string kind_name = kind.is_null() ? kUnknownKind : kind.as_string();
		auto found = std::ranges::find(kinds, kind_name, &KindTotal::kind);
		if (found == kinds.end()) found = kinds.insert(found, { .kind = kind_name });
		for (KindTotal* total : { &all, &*found }) {
			total->minutes += spent;
			total->active_minutes += active;
		}
		if (top.items().size() == kTopApps) continue;
		const std::string& process = row.at("process_name").as_string();
		top.push_back(Json::object({
			{ "process_name", process }, { "display_name", name_or(row.at("name"), process) }, { "kind", kind }, { "minutes", spent }, { "active_minutes", active_or_unknown(active) },
		}));
	}
	if (kinds.empty()) return {};
	std::ranges::stable_sort(kinds, std::greater<>(), &KindTotal::minutes);
	Json by_kind = Json::array();
	for (const KindTotal& kind : kinds) {
		by_kind.push_back(Json::object({ { "kind", kind.kind }, { "minutes", kind.minutes }, { "active_minutes", active_or_unknown(kind.active_minutes) } }));
	}
	return Json::object({
		{ "total_minutes", all.minutes }, { "active_minutes", active_or_unknown(all.active_minutes) }, { "by_kind", std::move(by_kind) }, { "top", std::move(top) },
	});
}

Json summarize_games(db::Database& db, const std::string& date) {
	const Json rows = db::select_all(db, R"sql(
		SELECT
		  appid,
		  MAX(name) AS name,
		  CAST(MAX(playtime_forever_min) - MIN(playtime_forever_min) AS INTEGER) AS minutes_played,
		  MIN(sampled_at) AS first_at,
		  MAX(sampled_at) AS last_at
		FROM steam_activity
		WHERE date(sampled_at, 'localtime') = ?
		GROUP BY appid
		HAVING MAX(playtime_forever_min) - MIN(playtime_forever_min) > 0
		ORDER BY minutes_played DESC
		LIMIT 20)sql", { date });
	double total = 0;
	Json items = Json::array();
	for (const Json& row : rows.items()) {
		const double played = row.at("minutes_played").as_number();
		if (played < 1) continue;
		total += played;
		items.push_back(Json::object({
			{ "appid", row.at("appid") }, { "name", name_or(row.at("name"), "appid:" + js::to_string(row.at("appid"))) }, { "minutes", played },
			{ "first_at", row.at("first_at") }, { "last_at", row.at("last_at") },
		}));
	}
	if (items.items().empty()) return {};
	return Json::object({ { "total_minutes", total }, { "items", std::move(items) } });
}

}
