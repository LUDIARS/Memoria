// Domain: transit-rides
#include "transit/routes.hpp"

#include <cmath>
#include <exception>
#include <optional>
#include <string>
#include <utility>

#include <portus/text.hpp>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "settings/store.hpp"
#include "transit/ride_detection.hpp"
#include "transit/rides.hpp"
#include "transit/station_search.hpp"
#include "transit/station_suggestions.hpp"

namespace memoria::server::transit {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr double kDefaultRides = 50;
constexpr double kMaxRides = 200;
constexpr double kDetectHours = 24;

struct Deps {
	db::SharedDatabase& database;
	EnvLookup env;
	runtime::StopFlag stop;
};

//設定の画面で登録した、地図の鍵を使い回す
std::string maps_key(const Deps& deps) {
	return deps.database.with(settings::load).text("maps.api_key");
}

Json items_reply(Json items) {
	return Json::object({ { "items", std::move(items) } });
}

//Number(…)。無い・数でないなら nullopt (空文字列は 0)
std::optional<double> finite_query(const RequestContext& ctx, std::string_view name) {
	const std::optional<std::string> text = ctx.query_first(name);
	if (!text) return std::nullopt;
	const double number = js::to_number(Json(*text));
	return std::isfinite(number) ? std::optional(number) : std::nullopt;
}

Reply configuration(const Deps& deps, const RequestContext&) {
	return http::json_reply(Json::object({ { "hasKey", !maps_key(deps).empty() }, { "source", "maps.api_key" } }));
}

Reply suggestions(const Deps& deps, const RequestContext& ctx) {
	const std::string name = ctx.query_first("q").value_or("");
	if (portus::ecma_trim(name).empty()) return http::json_reply(items_reply(Json::array()));
	try {
		return http::json_reply(items_reply(suggest_stations(deps.env, maps_key(deps), name, deps.stop)));
	} catch (const std::exception& error) {
		return http::error_reply(error.what(), 502);
	}
}

Reply local_stations(const Deps& deps, const RequestContext& ctx) {
	StationQuery query{ .name = ctx.query_first("q").value_or("") };
	if (portus::ecma_trim(query.name).empty()) return http::json_reply(items_reply(Json::array()));
	query.limit = finite_query(ctx, "limit").value_or(query.limit);
	Json source;
	const std::optional<double> latitude = finite_query(ctx, "lat");
	const std::optional<double> longitude = finite_query(ctx, "lon");
	if (latitude && longitude) {
		query.origin = geo::Point{ *latitude, *longitude };
		source = "query";
	}
	Json reply = deps.database.with([&](db::Database& db) {
		if (!query.origin && (query.origin = latest_position(db))) source = "gps";
		return items_reply(find_stations(db, query));
	});
	reply.set("gps_source", std::move(source));
	return http::json_reply(reply);
}

Reply record_ride(const Deps& deps, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	if (!js::truthy(body.at("from_station")) || !js::truthy(body.at("to_station"))) return http::error_reply("from_station / to_station required", 400);
	return http::json_reply(Json::object({ { "id", deps.database.with([&](db::Database& db) { return add_ride(db, body); }) } }), 201);
}

Reply list_rides(const Deps& deps, const RequestContext& ctx) {
	const std::optional<std::string> date = http::text_query(ctx, "date");
	const std::optional<std::string> sent_limit = ctx.query_first("limit");
	const double limit = http::js_min(kMaxRides, sent_limit ? js::to_number(Json(*sent_limit)) : kDefaultRides);
	return http::json_reply(items_reply(deps.database.with([&](db::Database& db) { return date ? rides_of_date(db, *date) : recent_rides(db, limit); })));
}

Reply detect(const Deps& deps, const RequestContext& ctx) {
	return http::json_reply(to_json(detect_rides(deps.database, ctx.query_first("since").value_or(hours_ago(kDetectHours)))));
}

Reply delete_ride(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	if (!std::isfinite(id)) return http::error_reply("invalid id", 400);
	return http::json_reply(Json::object({ { "deleted", deps.database.with([&](db::Database& db) { return remove_ride(db, id); }) } }));
}

}

http::Routes routes(db::SharedDatabase& database, EnvLookup env, runtime::StopFlag stop) {
	const Deps deps{ database, std::move(env), std::move(stop) };
	const auto route = [&deps](const char* method, const char* path, Reply (*handle)(const Deps&, const RequestContext&)) {
		return portus::RouteDef(method, path, [deps, handle](RequestContext& ctx) { return handle(deps, ctx); });
	};
	return {
		route("GET", "/api/transit/config", configuration),
		route("GET", "/api/transit/stations", suggestions),
		route("GET", "/api/transit/stations/local", local_stations),
		route("POST", "/api/transit/rides", record_ride),
		route("GET", "/api/transit/rides", list_rides),
		route("POST", "/api/transit/detect", detect),
		route("DELETE", "/api/transit/rides/{id}", delete_ride),
	};
}

}
