// Domain: location-and-presence
#include "workplaces/routes.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <optional>
#include <string>
#include <utility>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "settings/privacy.hpp"
#include "settings/store.hpp"
#include "wifi/current.hpp"
#include "workplaces/checkin.hpp"
#include "workplaces/match.hpp"
#include "workplaces/place_lookup.hpp"
#include "workplaces/store.hpp"
#include "workplaces/work_sessions.hpp"

namespace memoria::server::workplaces {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

struct Deps {
	db::SharedDatabase& database;
	runtime::StopFlag stop;
};

Reply not_found() {
	return http::error_reply("not found", 404);
}

Reply position_required() {
	return http::error_reply("latitude+longitude required", 400);
}

std::optional<geo::Point> sent_position(const Json& body) {
	const geo::Point at{ js::to_number(body.find("latitude")), js::to_number(body.find("longitude")) };
	if (!std::isfinite(at.latitude) || !std::isfinite(at.longitude)) return std::nullopt;
	return at;
}

bool finds_workplace(const Deps& deps) {
	return settings::feature_enabled(deps.database.with(settings::load), "workplace_geo_enabled");
}

Json or_null(const std::optional<std::string>& value) {
	return value ? Json(*value) : Json();
}

Reply current_network(const Deps& deps, const RequestContext&) {
	if (!finds_workplace(deps)) return http::json_reply(Json::object({ { "supported", false }, { "reason", "workplace_geo disabled" } }));
	const wifi::Wifi found = wifi::current_wifi(*deps.stop).value_or(wifi::Wifi{});
	const bool is_wired = wifi::is_wired_now();
	const Json places = deps.database.with([](db::Database& db) { return list(db); });
	const Json* place = found.ssid ? place_with_wifi(places, *found.ssid) : nullptr;
	const char* source = place ? "wifi" : "wired";
	if (!place && is_wired) place = home_place(places);
	return http::json_reply(Json::object({
		{ "supported", true }, { "ssid", or_null(found.ssid) }, { "bssid", or_null(found.bssid) }, { "platform", wifi::platform_name() }, { "wired", is_wired },
		{ "workplace", place ? Json::object({ { "id", place->at("id") }, { "name", place->at("name") } }) : Json() }, { "source", place ? Json(source) : Json() },
	}));
}

Reply show_list(const Deps& deps, const RequestContext& ctx) {
	const double limit = std::min(http::number_query_or(ctx, "limit", kDefaultLimit), kMaxPlaces);
	const double offset = std::max(0.0, http::number_query_or(ctx, "offset", 0));
	return http::json_reply(Json::object({ { "items", deps.database.with([&](db::Database& db) { return list(db, limit, offset); }) } }));
}

Reply create(const Deps& deps, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const std::string name = js::trimmed(body.at("name"));
	if (name.empty()) return http::error_reply("name required", 400);
	Json location = deps.database.with([&](db::Database& db) { return find(db, static_cast<double>(insert(db, name, body))); });
	return http::json_reply(Json::object({ { "location", std::move(location) } }), 201);
}

Reply change(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	const Json body = http::read_json_object(ctx);
	return deps.database.with([&](db::Database& db) {
		if (find(db, id).is_null()) return not_found();
		update(db, id, body);
		return http::json_reply(Json::object({ { "location", find(db, id) } }));
	});
}

Reply erase(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	return deps.database.with([&](db::Database& db) {
		if (find(db, id).is_null()) return not_found();
		remove(db, id);
		return http::json_reply(Json::object({ { "ok", true } }));
	});
}

Reply resolve_place(const Deps& deps, const RequestContext& ctx) {
	const std::optional<geo::Point> at = sent_position(http::read_json_object(ctx));
	if (!at) return position_required();
	const settings::Values values = deps.database.with(settings::load);
	try {
		return http::json_reply(look_up_place(values, *at, deps.stop));
	} catch (const std::exception& error) {
		return http::error_reply(error.what(), 502);
	}
}

Reply position_checkin(const Deps& deps, const RequestContext& ctx) {
	const std::optional<geo::Point> at = sent_position(http::read_json_object(ctx));
	if (!at) return position_required();
	if (!finds_workplace(deps)) return http::error_reply("workplace_geo disabled", 403);
	return http::json_reply(deps.database.with([&](db::Database& db) { return check_in_by_position(db, *at, portus::now_ms()); }));
}

Reply wifi_checkin(const Deps& deps, const RequestContext& ctx) {
	const std::string ssid(portus::ecma_trim(http::read_json_object(ctx).at("ssid").as_string()));
	if (ssid.empty()) return http::error_reply("ssid required", 400);
	if (!finds_workplace(deps)) return http::error_reply("workplace_geo disabled", 403);
	const bool is_wired = wifi::is_wired_now();
	return http::json_reply(deps.database.with([&](db::Database& db) { return check_in_by_wifi(db, ssid, is_wired, portus::now_ms()); }));
}

Reply sessions_of_day(const Deps& deps, const RequestContext& ctx) {
	const std::optional<std::string> date = http::date_query(ctx, "date");
	if (!date) return http::error_reply("date=YYYY-MM-DD required", 400);
	return http::json_reply(deps.database.with([&](db::Database& db) { return work_sessions(db, *date); }));
}

}

http::Routes routes(db::SharedDatabase& database, runtime::StopFlag stop) {
	const auto route = [deps = Deps{ database, std::move(stop) }](const char* method, const char* path, Reply (*handle)(const Deps&, const RequestContext&)) {
		return portus::RouteDef(method, path, [deps, handle](RequestContext& ctx) { return handle(deps, ctx); });
	};
	return {
		route("GET", "/api/wifi/current", current_network),
		route("GET", "/api/work-locations", show_list),
		route("POST", "/api/work-locations", create),
		route("PATCH", "/api/work-locations/{id}", change),
		route("DELETE", "/api/work-locations/{id}", erase),
		route("POST", "/api/work-locations/resolve-place", resolve_place),
		route("POST", "/api/work-locations/checkin", position_checkin),
		route("POST", "/api/work-locations/wifi-checkin", wifi_checkin),
		route("GET", "/api/work-sessions", sessions_of_day),
	};
}

}
