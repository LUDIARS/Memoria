// Domain: environment-sensing
#include "weather/asked_location.hpp"

#include <cmath>
#include <string>

#include <portus/text.hpp>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "settings/privacy.hpp"
#include "settings/store.hpp"
#include "weather/snapshots.hpp"

namespace memoria::server::weather {

namespace {

//http::number_query と違い、数でない値も断らずに、書いていないのと同じに読む
std::optional<double> finite_number(const std::optional<std::string>& text) {
	const std::optional<double> value = text ? portus::js_number(*text) : std::nullopt;
	return value && std::isfinite(*value) ? value : std::nullopt;
}

}

bool is_enabled(db::SharedDatabase& database) {
	return settings::feature_enabled(database.with(settings::load), "weather_enabled");
}

std::optional<portus::Reply> refuse_when_disabled(db::SharedDatabase& database) {
	if (is_enabled(database)) return std::nullopt;
	return http::error_reply("weather feature disabled", 404);
}

std::optional<geo::Point> location_query(const portus::RequestContext& ctx) {
	const std::optional<double> latitude = finite_number(http::text_query(ctx, "lat"));
	const std::optional<double> longitude = finite_number(http::text_query(ctx, "lon"));
	if (!latitude || !longitude) return std::nullopt;
	return geo::Point{ *latitude, *longitude };
}

std::optional<AskedLocation> asked_location(db::SharedDatabase& database, const portus::RequestContext& ctx) {
	return asked_location(database, location_query(ctx));
}

std::optional<AskedLocation> asked_location(db::SharedDatabase& database, const std::optional<geo::Point>& wanted) {
	if (wanted) return AskedLocation{ *wanted, "query" };
	return database.with([](db::Database& db) -> std::optional<AskedLocation> {
		if (const std::optional<geo::Point> at = fixed_location(settings::load(db))) return AskedLocation{ *at, "fixed" };
		if (const std::optional<geo::Point> at = latest_gps(db)) return AskedLocation{ *at, "gps" };
		return std::nullopt;
	});
}

}
