// Domain: home-presence-notice
#include "home_presence/place.hpp"

#include <cmath>

#include "db/json_row.hpp"
#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "weather/snapshots.hpp"

namespace memoria::server::home_presence {

using portus::Json;

namespace {

constexpr double kDefaultRadiusM = 150;
constexpr double kWeatherRadiusM = 200;		//天気の固定の場所には半径が無い
constexpr double kMaxAccuracyM = 300;

bool is_on_earth(const geo::Point& at) {
	return std::abs(at.latitude) <= 90 && std::abs(at.longitude) <= 180 && !(at.latitude == 0 && at.longitude == 0);
}

}

std::optional<Home> find_home(db::Database& db, const settings::Values& values) {
	const Json row = db::select_one(db, R"sql(
		SELECT name, latitude, longitude, radius_m FROM work_locations
		WHERE is_home = 1 AND latitude IS NOT NULL AND longitude IS NOT NULL
		ORDER BY id LIMIT 1)sql");
	if (row.at("latitude").is_number() && row.at("longitude").is_number()) {
		const geo::Point at{ row.at("latitude").as_number(), row.at("longitude").as_number() };
		const double radius_m = js::to_number(row.at("radius_m"));
		if (is_on_earth(at)) return Home{ at, std::isfinite(radius_m) && radius_m > 0 ? radius_m : kDefaultRadiusM, "work_location", row.at("name").as_string() };
	}
	const std::optional<geo::Point> fixed = weather::fixed_location(values);
	if (!fixed || !is_on_earth(*fixed)) return std::nullopt;
	return Home{ *fixed, kWeatherRadiusM, "weather", "天気の固定座標" };
}

std::optional<Fix> latest_fix(db::Database& db) {
	const Json row = db::select_one(db, R"sql(
		SELECT lat, lon, recorded_at FROM gps_locations
		WHERE user_id = 'me' AND (accuracy_m IS NULL OR accuracy_m <= ?)
		ORDER BY recorded_at DESC LIMIT 1)sql", { kMaxAccuracyM });
	const std::optional<std::int64_t> recorded_at = js::parse_date(row.at("recorded_at").as_string());
	if (!recorded_at) return std::nullopt;
	return Fix{ { row.at("lat").as_number(), row.at("lon").as_number() }, *recorded_at };
}

}
