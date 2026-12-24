// Domain: environment-sensing
#include <cmath>
#include <exception>
#include <optional>
#include <string>
#include <utility>

#include <portus/util.hpp>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "js/local_time.hpp"
#include "settings/privacy.hpp"
#include "settings/store.hpp"
#include "weather/asked_location.hpp"
#include "weather/routes.hpp"
#include "weather/snapshots.hpp"

namespace memoria::server::weather {

using portus::Json;
using portus::Reply;
using portus::RequestContext;
using portus::RouteDef;

namespace {

constexpr std::int64_t kFreshMs = 30 * 60 * 1000;		//この間は聞き直さない
constexpr int kBadGateway = 502;

Reply fetch_failed(const std::exception& error) {
	return http::error_reply(std::string("fetch failed: ") + error.what(), kBadGateway);
}

struct Card {
	std::string date;
	double fetched_at = 0;
	const char* source = nullptr;		//どこから来た予報か。取ってあったものを日付で見るときは出さない
};

Reply card_reply(const Card& card, const Forecast& forecast) {
	Json out = Json::object({ { "date", card.date }, { "lat", forecast.at.latitude }, { "lon", forecast.at.longitude }, { "fetched_at", card.fetched_at } });
	if (card.source) out.set("source", card.source);
	out.set("forecast", to_json(forecast));
	out.set("summary", summarize(forecast, card.date, portus::now_ms()));
	return http::json_reply(out);
}

Reply today(const WeatherDeps& deps, const RequestContext& ctx) {
	if (std::optional<Reply> refusal = refuse_when_disabled(deps.database)) return *std::move(refusal);
	const std::string date = js::local_date(portus::now_ms());
	if (http::text_query(ctx, "force") != "1") {
		const std::optional<Snapshot> known = deps.database.with([&](db::Database& db) { return latest_snapshot_of(db, date); });
		if (known && static_cast<double>(portus::now_ms()) - known->fetched_at < kFreshMs) return card_reply({ date, known->fetched_at, "cache" }, known->forecast);
	}
	const std::optional<AskedLocation> location = asked_location(deps.database, ctx);
	if (!location) return http::error_reply("no location available — set ?lat= & lon=, weather.fixed_lat/lon, or enable GPS", 400);
	try {
		const Forecast forecast = fetch_forecast(location->at, deps.env, deps.stop);
		deps.database.with([&](db::Database& db) { insert_snapshot(db, date, forecast); });
		return card_reply({ date, static_cast<double>(portus::now_ms()), location->source }, forecast);
	} catch (const std::exception& error) {
		return fetch_failed(error);
	}
}

Reply forecast_at(const WeatherDeps& deps, const RequestContext& ctx) {
	if (std::optional<Reply> refusal = refuse_when_disabled(deps.database)) return *std::move(refusal);
	const std::optional<geo::Point> at = location_query(ctx);
	if (!at) return http::error_reply("lat and lon required", 400);
	try {
		const Forecast forecast = fetch_forecast(*at, deps.env, deps.stop);
		const std::int64_t now = portus::now_ms();
		return http::json_reply(Json::object({ { "forecast", to_json(forecast) }, { "summary", summarize(forecast, js::local_date(now), now) } }));
	} catch (const std::exception& error) {
		return fetch_failed(error);
	}
}

Reply saved(const std::optional<Snapshot>& snapshot) {
	return snapshot ? card_reply({ .date = snapshot->date, .fetched_at = snapshot->fetched_at }, snapshot->forecast) : http::error_reply("no snapshot", 404);
}

Reply saved_on(db::SharedDatabase& database, const RequestContext& ctx) {
	const std::string date = http::text_param(ctx, "date");
	if (!http::looks_like_date(date)) return http::error_reply("invalid date", 400);
	return saved(database.with([&](db::Database& db) { return latest_snapshot_of(db, date); }));
}

Reply location_settings(db::SharedDatabase& database) {
	const settings::Values values = database.with(settings::load);
	const std::optional<geo::Point> fixed = fixed_location(values);
	return http::json_reply(Json::object({
		{ "fixed_lat", fixed ? Json(fixed->latitude) : Json() }, { "fixed_lon", fixed ? Json(fixed->longitude) : Json() },
		{ "rain_alert_enabled", settings::feature_enabled(values, "weather_rain_alert_enabled") },
	}));
}

struct Coordinate {
	const char* field;
	const char* setting;
	double limit;
};

Reply change_location(db::SharedDatabase& database, const RequestContext& ctx) {
	constexpr Coordinate kCoordinates[] = { { "lat", "weather.fixed_lat", 90 }, { "lon", "weather.fixed_lon", 180 } };
	const Json body = http::read_json_object(ctx);
	settings::Patch patch;
	for (const Coordinate& coordinate : kCoordinates) {
		const Json* value = body.find(coordinate.field);
		if (!value) continue;
		if (value->is_null() || *value == Json("")) {
			patch[coordinate.setting] = "";
			continue;
		}
		const double degrees = js::to_number(*value);
		if (!std::isfinite(degrees) || std::abs(degrees) > coordinate.limit) {
			const std::string limit = js::to_string(coordinate.limit);
			return http::error_reply(std::string(coordinate.field) + " must be -" + limit + ".." + limit, 400);
		}
		patch[coordinate.setting] = js::to_string(degrees);
	}
	if (patch.empty()) return http::error_reply("lat or lon required", 400);
	database.with([&](db::Database& db) { settings::save(db, patch); });
	return http::json_reply(Json::object({ { "ok", true } }));
}

}

http::Routes forecast_routes(const WeatherDeps& deps) {
	db::SharedDatabase& database = deps.database;
	return {
		RouteDef("GET", "/api/weather/today", [deps](RequestContext& ctx) { return today(deps, ctx); }),
		RouteDef("GET", "/api/weather/forecast", [deps](RequestContext& ctx) { return forecast_at(deps, ctx); }),
		RouteDef("GET", "/api/weather/snapshot/{date}", [&database](RequestContext& ctx) { return saved_on(database, ctx); }),
		RouteDef("GET", "/api/weather/config", [&database](RequestContext&) { return location_settings(database); }),
		RouteDef("PATCH", "/api/weather/config", [&database](RequestContext& ctx) { return change_location(database, ctx); }),
		RouteDef("GET", "/api/weather/latest", [&database](RequestContext&) { return saved(database.with(latest_snapshot)); }),
	};
}

}
