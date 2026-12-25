// Domain: environment-sensing
#include "weather/ensemble_runs.hpp"

#include <portus/util.hpp>

#include "chains/number_text.hpp"
#include "db/json_row.hpp"
#include "js/coerce.hpp"
#include "js/local_time.hpp"
#include "weather/settings.hpp"

namespace memoria::server::weather {

using portus::Json;

namespace {

const chains::Part kCollect{ .name = "collect", .failure = "storage-failed" };
const chains::Part kAggregate{ .name = "aggregate", .failure = "storage-failed", .after = "collect", .effect = portus::UnitEffect::committed };

Json view_of(const Json& row) {
	Json out = Json::object();
	for (const char* column : { "id", "fetched_at", "date", "lat", "lon", "label", "agreement_threshold" }) out.set(column, row.at(column));
	const auto parsed = [&](const char* column) { return js::truthy(row.at(column)) ? Json::parse(row.at(column).as_string()) : Json::array(); };
	out.set("sources", parsed("sources_json"));
	out.set("hours", parsed("hours_json"));
	return out;
}

}

EnsembleRun run_ensemble(const WeatherDeps& deps, const EnsembleQuestion& question, chains::Step& step) {
	step.plan(kCollect);
	step.plan(kAggregate);
	const WeatherSettings settings = weather_settings(deps.database.with(settings::load));
	const std::vector<SourceForecast> forecasts = step.run(kCollect, [&](chains::Step& unit) { return ask_sources(question.at, settings.keys, settings.source_ids, deps.env, unit); });
	return step.run(kAggregate, [&](chains::Step& unit) {
		EnsembleRun run{ .date = js::local_date(question.now_ms), .agreement_threshold = settings.agreement_threshold, .sources = Json::array(), .hours = aggregate(forecasts) };
		for (const SourceForecast& forecast : forecasts) {
			++(forecast.error ? run.failed : run.answered);
			run.sources.push_back(Json::object({
				{ "id", forecast.source_id }, { "ok", !forecast.error }, { "error", forecast.error ? Json(*forecast.error) : Json() }, { "points", forecast.points.size() },
			}));
		}
		if (question.needs_answer && run.answered == 0) throw chains::Failure("no-source", true, "どの予報も取れませんでした");
		run.snapshot_id = deps.database.with([&](db::Database& db) {
			return db::execute(db, "INSERT INTO weather_ensemble_snapshots (fetched_at, date, lat, lon, label, agreement_threshold, sources_json, hours_json) VALUES (?, ?, ?, ?, ?, ?, ?, ?)", {
				portus::now_ms(), run.date, question.at.latitude, question.at.longitude, question.label ? Json(*question.label) : Json(), run.agreement_threshold, run.sources.dump(), to_json(run.hours).dump(),
			}).last_insert_rowid;
		});
		unit.result(Json::object({ { "snapshot_id", run.snapshot_id }, { "answered", run.answered }, { "failed", run.failed } }));
		return run;
	});
}

Json without_decimals(const Json& view) {
	return chains::numbers_as_text(view, { "lat", "lon", "agreement_threshold", "agreement", "avgPop", "maxPrecipMm", "popAtOnset", "willRain" });
}

Json list_ensembles(db::Database& db, double limit) {
	Json out = Json::array();
	const Json rows = db::select_all(db, "SELECT * FROM weather_ensemble_snapshots ORDER BY fetched_at DESC LIMIT ?", { limit });
	for (const Json& row : rows.items()) out.push_back(view_of(row));
	return out;
}

Json find_ensemble(db::Database& db, double id) {
	const Json row = db::select_one(db, "SELECT * FROM weather_ensemble_snapshots WHERE id = ?", { id });
	return row.is_null() ? row : view_of(row);
}

}
