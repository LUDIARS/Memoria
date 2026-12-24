// Domain: environment-sensing
#include "meals/location.hpp"

#include <cmath>
#include <cstdint>
#include <format>
#include <limits>

#include "db/json_row.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"

namespace memoria::server::meals {

using portus::Json;

namespace {

constexpr std::int64_t kWindowMs = 5 * 60 * 1000;

std::string hour_and_minute(const std::string& recorded_at) {
	const auto at = js::parse_date(recorded_at);
	if (!at) return recorded_at;
	const js::LocalTime time = js::local_time(*at);
	return std::format("{:02}:{:02}", time.hour, time.minute);
}

//同じ近さなら、先に記録された点。無ければ null
Json nearest_fix(db::Database& db, std::int64_t at_ms) {
	const Json rows = db::select_all(db, R"sql(
		SELECT recorded_at, lat, lon FROM gps_locations
		WHERE user_id = 'me' AND recorded_at BETWEEN ? AND ? ORDER BY recorded_at)sql",
		{ js::iso_string(static_cast<double>(at_ms - kWindowMs)), js::iso_string(static_cast<double>(at_ms + kWindowMs)) });
	const auto distance = [&](const Json& row) {
		const auto at = js::parse_date(row.at("recorded_at").as_string());
		return at ? std::fabs(static_cast<double>(*at - at_ms)) : std::numeric_limits<double>::quiet_NaN();
	};
	Json best;
	double best_distance = 0;
	for (const Json& row : rows.items()) {
		const double candidate = distance(row);
		if (!best.is_null() && !(candidate < best_distance)) continue;
		best = row;
		best_distance = candidate;
	}
	return best;
}

}

Location locate(db::Database& db, const std::optional<Point>& manual, const std::optional<Point>& photo, std::int64_t eaten_at_ms) {
	if (manual) return { manual->lat, manual->lon, kManualSource, kManualLabel };
	if (photo) return { photo->lat, photo->lon, "exif", "写真メタデータ (EXIF)" };
	const Json fix = nearest_fix(db, eaten_at_ms);
	if (fix.is_null()) return {};
	return { fix.at("lat").as_number(), fix.at("lon").as_number(), "gps_track", "GPS 軌跡 ±5分 (" + hour_and_minute(fix.at("recorded_at").as_string()) + ")" };
}

}
