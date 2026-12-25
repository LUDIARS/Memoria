// Domain: environment-sensing
#include "weather/asked_location.hpp"

#include <cmath>
#include <limits>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "settings/privacy.hpp"
#include "settings/store.hpp"
#include "weather/snapshots.hpp"

namespace memoria::server::weather {

std::optional<portus::Reply> refuse_when_disabled(db::SharedDatabase& database) {
	if (settings::feature_enabled(database.with(settings::load), "weather_enabled")) return std::nullopt;
	return http::error_reply("weather feature disabled", 404);
}

std::optional<geo::Point> location_query(const portus::RequestContext& ctx) {
	constexpr double kMissing = std::numeric_limits<double>::quiet_NaN();
	const geo::Point at{ http::number_query(ctx, "lat", kMissing), http::number_query(ctx, "lon", kMissing) };
	if (!std::isfinite(at.latitude) || !std::isfinite(at.longitude)) return std::nullopt;
	return at;
}

std::optional<AskedLocation> asked_location(db::SharedDatabase& database, const portus::RequestContext& ctx) {
	if (const std::optional<geo::Point> at = location_query(ctx)) return AskedLocation{ *at, "query" };
	return database.with([](db::Database& db) -> std::optional<AskedLocation> {
		if (const std::optional<geo::Point> at = fixed_location(settings::load(db))) return AskedLocation{ *at, "fixed" };
		if (const std::optional<geo::Point> at = latest_gps(db)) return AskedLocation{ *at, "gps" };
		return std::nullopt;
	});
}

}
