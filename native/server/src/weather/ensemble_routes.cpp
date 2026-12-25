// Domain: environment-sensing
#include <algorithm>
#include <cmath>
#include <exception>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <lapilli/js_math.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "settings/store.hpp"
#include "weather/asked_location.hpp"
#include "weather/briefing.hpp"
#include "weather/ensemble_runs.hpp"
#include "weather/routes.hpp"
#include "weather/settings.hpp"
#include "weather/targets.hpp"

namespace memoria::server::weather {

using portus::Json;
using portus::Reply;
using portus::RequestContext;
using portus::RouteDef;

namespace {

constexpr double kDefaultSnapshots = 30;
constexpr double kMaxSnapshots = 100;
constexpr int kBadGateway = 502;

constexpr const char* kEnsembleLane = "weather-ensemble";
constexpr const char* kTargetLane = "weather-targets";
constexpr const char* kTargetToday = "today";

const chains::Operation kEnsemble{ .number = 0x1830, .root = "weather-ensemble", .timeout_ms = 20'000, .lane = kEnsembleLane, .max_running = 2, .is_same_machine_only = true, .is_durable = true };
const chains::Operation kTargets{ .number = 0x1831, .root = "weather-targets", .timeout_ms = 65'000, .lane = kTargetLane, .is_same_machine_only = true, .is_durable = true };
const chains::Operation kBriefing{ .number = 0x1832, .root = "weather-briefing", .timeout_ms = 480'000, .lane = kBriefingLane, .is_same_machine_only = true, .is_durable = true };

Json ensemble_view(const EnsembleRun& run, const AskedLocation& location) {
	return Json::object({
		{ "snapshot_id", run.snapshot_id }, { "date", run.date }, { "lat", location.at.latitude }, { "lon", location.at.longitude }, { "source", location.source },
		{ "agreement_threshold", run.agreement_threshold }, { "sources", run.sources },
		{ "hours", to_json(hours_for_day(run.hours, run.date, portus::now_ms())) }, { "hours_all", to_json(run.hours) },
	});
}

Reply ensemble(const WeatherDeps& deps, chains::Ledger& ledger, const RequestContext& ctx) {
	if (std::optional<Reply> refusal = refuse_when_disabled(deps.database)) return *std::move(refusal);
	const std::optional<AskedLocation> location = asked_location(deps.database, ctx);
	if (!location) return http::error_reply("no location available", 400);
	try {
		Json view;
		(void)ledger.run_here(kEnsembleLane, "", [&](chains::Step& step) {
			view = ensemble_view(run_ensemble(deps, { .at = location->at, .label = ctx.query_first("label"), .now_ms = portus::now_ms() }, step), *location);
			return without_decimals(view);
		});
		return http::json_reply(view);
	} catch (const std::exception& error) {
		return http::error_reply(std::string("ensemble failed: ") + error.what(), kBadGateway);
	}
}

Reply snapshots(db::SharedDatabase& database, const RequestContext& ctx) {
	const double limit = std::clamp(http::number_query_or(ctx, "limit", kDefaultSnapshots), 1.0, kMaxSnapshots);
	return http::json_reply(Json::object({ { "snapshots", database.with([&](db::Database& db) { return list_ensembles(db, limit); }) } }));
}

Reply snapshot(db::SharedDatabase& database, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	if (!lapilli::js_math::js_is_integer(id)) return http::error_reply("invalid id", 400);
	const Json found = database.with([&](db::Database& db) { return find_ensemble(db, id); });
	return found.is_null() ? http::error_reply("not found", 404) : http::json_reply(found);
}

chains::Order ensemble_order(const WeatherDeps& deps, chains::Ledger& ledger, const Json& params) {
	const auto coordinate = [&](const char* name) { return params.at(name).is_null() ? std::numeric_limits<double>::quiet_NaN() : js::to_number(params.at(name)); };
	const geo::Point written{ coordinate("lat"), coordinate("lon") };
	const bool is_written = std::isfinite(written.latitude) && std::isfinite(written.longitude);
	const std::optional<AskedLocation> location = asked_location(deps.database, is_written ? std::optional(written) : std::nullopt);
	if (!location) throw chains::invalid_argument("no location available");
	return { "", [deps, &ledger, location = *location, label = js::string_only(params.at("label"))](const chains::WorkPtr& work) {
		ledger.run_in_background(work, [deps, location, label](chains::Step& step) {
			return without_decimals(ensemble_view(run_ensemble(deps, { .at = location.at, .label = label, .now_ms = portus::now_ms(), .needs_answer = true }, step), location));
		});
	} };
}

Json targets_view(const std::vector<Target>& targets) {
	return Json::object({ { "targets", to_json(targets) } });
}

Reply targets(const WeatherDeps& deps, chains::Ledger& ledger) {
	if (std::optional<Reply> refusal = refuse_when_disabled(deps.database)) return *std::move(refusal);
	Json view;
	(void)ledger.run_here(kTargetLane, kTargetToday, [&](chains::Step& step) { return without_decimals(view = targets_view(resolve_targets(deps, portus::now_ms(), step))); });
	return http::json_reply(view);
}

Reply briefing(const WeatherDeps& deps, BriefingMaker& briefings) {
	if (std::optional<Reply> refusal = refuse_when_disabled(deps.database)) return *std::move(refusal);
	try {
		return http::json_reply(to_json(briefings.make_now()));
	} catch (const std::exception& error) {
		return http::error_reply(std::string("briefing failed: ") + error.what(), kBadGateway);
	}
}

//鍵そのものは返さず、入っているかだけを返す
Reply source_settings(db::SharedDatabase& database) {
	const WeatherSettings settings = weather_settings(database.with(settings::load));
	Json sources = Json::array();
	for (const SourceInfo& source : all_sources()) {
		sources.push_back(Json::object({
			{ "id", source.id }, { "label", source.label }, { "enabled", std::ranges::find(settings.source_ids, source.id) != settings.source_ids.end() },
			{ "available", is_available(source, settings.keys) },
		}));
	}
	return http::json_reply(Json::object({
		{ "sources", std::move(sources) }, { "has_openweathermap_key", !settings.keys.openweathermap.empty() }, { "has_weatherapi_key", !settings.keys.weatherapi.empty() },
		{ "agreement_threshold", settings.agreement_threshold },
		{ "briefing", Json::object({ { "enabled", settings.briefing.is_enabled }, { "hour", settings.briefing.hour }, { "notifyWhenClear", settings.briefing.notify_when_clear } }) },
	}));
}

std::string known_sources_in(const Json& ids) {
	std::string out;
	for (const Json& id : ids.items()) {
		if (id.is_string() && is_known_source(id.as_string())) out += (out.empty() ? "" : ",") + id.as_string();
	}
	return out;
}

struct BodyField {
	const char* name;
	const char* setting;
};

//型の違う項目は無視する
settings::Patch source_patch(const Json& body) {
	constexpr BodyField kKeys[] = { { "openweathermap_api_key", "weather.sources.openweathermap.api_key" }, { "weatherapi_api_key", "weather.sources.weatherapi.api_key" } };
	constexpr BodyField kSwitches[] = { { "briefing_enabled", "weather.morning_briefing.enabled" }, { "notify_when_clear", "weather.morning_briefing.notify_when_clear" } };
	settings::Patch patch;
	if (body.at("enabled").is_array()) patch["weather.sources.enabled"] = known_sources_in(body.at("enabled"));
	for (const BodyField& key : kKeys) {
		if (const Json& value = body.at(key.name); value.is_string()) patch[key.setting] = std::string(portus::ecma_trim(value.as_string()));
	}
	if (const Json& threshold = body.at("agreement_threshold"); threshold.is_number()) patch["weather.agreement_threshold"] = js::to_string(threshold);
	if (const Json& hour = body.at("briefing_hour"); hour.is_number()) patch["weather.morning_briefing.hour"] = js::to_string(lapilli::js_math::js_round(hour.as_number()));
	for (const BodyField& item : kSwitches) {
		if (const Json& value = body.at(item.name); value.is_bool()) patch[item.setting] = value.as_bool() ? "true" : "false";
	}
	return patch;
}

Reply change_sources(db::SharedDatabase& database, const RequestContext& ctx) {
	const settings::Patch patch = source_patch(http::read_json_object(ctx));
	if (patch.empty()) return http::error_reply("nothing to update", 400);
	database.with([&](db::Database& db) { settings::save(db, patch); });
	return http::json_reply(Json::object({ { "ok", true } }));
}

}

http::Routes ensemble_routes(const WeatherDeps& deps, BriefingMaker& briefings, chains::Ledger& ledger) {
	db::SharedDatabase& database = deps.database;
	//天気の機能が切ってあれば断ってから、order(params) を呼ぶ
	const auto when_enabled = [&database](auto order) {
		return [&database, order = std::move(order)](const RequestContext&, const Json& params) {
			if (!is_enabled(database)) throw chains::not_found("weather feature disabled");
			return order(params);
		};
	};
	return {
		RouteDef("GET", "/api/weather/ensemble", [deps, &ledger](RequestContext& ctx) { return ensemble(deps, ledger, ctx); }),
		chains::chain_only("/api/weather/ensemble", kEnsemble, when_enabled([deps, &ledger](const Json& params) { return ensemble_order(deps, ledger, params); }), ledger),
		RouteDef("GET", "/api/weather/ensemble/snapshots", [&database](RequestContext& ctx) { return snapshots(database, ctx); }),
		RouteDef("GET", "/api/weather/ensemble/snapshot/{id}", [&database](RequestContext& ctx) { return snapshot(database, ctx); }),
		RouteDef("GET", "/api/weather/targets", [deps, &ledger](RequestContext&) { return targets(deps, ledger); }),
		chains::chain_only("/api/weather/targets", kTargets, when_enabled([deps, &ledger](const Json&) {
			return chains::Order{ kTargetToday, [deps, &ledger](const chains::WorkPtr& work) {
				ledger.run_in_background(work, [deps](chains::Step& step) { return without_decimals(targets_view(resolve_targets(deps, portus::now_ms(), step))); });
			} };
		}), ledger),
		RouteDef("GET", "/api/weather/briefing", [deps, &briefings](RequestContext&) { return briefing(deps, briefings); }),
		chains::chain_only("/api/weather/briefing", kBriefing, when_enabled([&briefings](const Json& params) {
			return chains::Order{ kBriefingTarget, [&briefings, is_forced = js::truthy(params.at("force"))](const chains::WorkPtr& work) { briefings.start(is_forced, work); } };
		}), ledger),
		RouteDef("GET", "/api/weather/sources", [&database](RequestContext&) { return source_settings(database); }),
		RouteDef("PATCH", "/api/weather/sources", [&database](RequestContext& ctx) { return change_sources(database, ctx); }),
	};
}

}
