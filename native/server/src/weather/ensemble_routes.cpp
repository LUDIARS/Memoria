// Domain: environment-sensing
#include <algorithm>
#include <cmath>
#include <exception>
#include <optional>
#include <string>

#include <lapilli/js_math.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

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

Reply ensemble(const WeatherDeps& deps, const RequestContext& ctx) {
	if (std::optional<Reply> refusal = refuse_when_disabled(deps.database)) return *std::move(refusal);
	const std::optional<AskedLocation> location = asked_location(deps.database, ctx);
	if (!location) return http::error_reply("no location available", 400);
	try {
		const EnsembleRun run = run_ensemble(deps, location->at, ctx.query_first("label"), portus::now_ms());
		return http::json_reply(Json::object({
			{ "snapshot_id", run.snapshot_id }, { "date", run.date }, { "lat", location->at.latitude }, { "lon", location->at.longitude }, { "source", location->source },
			{ "agreement_threshold", run.agreement_threshold }, { "sources", run.sources },
			{ "hours", to_json(hours_for_day(run.hours, run.date, portus::now_ms())) }, { "hours_all", to_json(run.hours) },
		}));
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

Reply targets(const WeatherDeps& deps) {
	if (std::optional<Reply> refusal = refuse_when_disabled(deps.database)) return *std::move(refusal);
	return http::json_reply(Json::object({ { "targets", to_json(resolve_targets(deps, portus::now_ms())) } }));
}

Reply briefing(const WeatherDeps& deps) {
	if (std::optional<Reply> refusal = refuse_when_disabled(deps.database)) return *std::move(refusal);
	try {
		return http::json_reply(to_json(build_briefing(deps, portus::now_ms())));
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

http::Routes ensemble_routes(const WeatherDeps& deps) {
	db::SharedDatabase& database = deps.database;
	return {
		RouteDef("GET", "/api/weather/ensemble", [deps](RequestContext& ctx) { return ensemble(deps, ctx); }),
		RouteDef("GET", "/api/weather/ensemble/snapshots", [&database](RequestContext& ctx) { return snapshots(database, ctx); }),
		RouteDef("GET", "/api/weather/ensemble/snapshot/{id}", [&database](RequestContext& ctx) { return snapshot(database, ctx); }),
		RouteDef("GET", "/api/weather/targets", [deps](RequestContext&) { return targets(deps); }),
		RouteDef("GET", "/api/weather/briefing", [deps](RequestContext&) { return briefing(deps); }),
		RouteDef("GET", "/api/weather/sources", [&database](RequestContext&) { return source_settings(database); }),
		RouteDef("PATCH", "/api/weather/sources", [&database](RequestContext& ctx) { return change_sources(database, ctx); }),
	};
}

}
