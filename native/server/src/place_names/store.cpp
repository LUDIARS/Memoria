// Domain: location-and-presence
#include "place_names/store.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include <portus/util.hpp>

namespace memoria::server::place_names {

namespace {

constexpr double kNearbyM = 10;
constexpr double kMetersPerDegree = 111'320;
constexpr double kMinCosine = 0.1;		//極の近くで範囲が広がりすぎないように
constexpr std::int64_t kMsPerSecond = 1000;

}

Progress progress_of(db::Database& db, std::int64_t id) {
	return db.prepare("SELECT place_resolved_at FROM gps_locations WHERE id = ?").bind_all(id)
		.first([](const auto& row) { return row.column_double(0) != 0 ? Progress::resolved : Progress::open; }).value_or(Progress::missing);
}

std::vector<Fix> unresolved(db::Database& db, double limit) {
	std::vector<Fix> out;
	db.prepare(R"sql(
		SELECT id, lat, lon FROM gps_locations
		WHERE place_resolved_at IS NULL
		ORDER BY id DESC
		LIMIT ?)sql")
		.bind_all(limit).for_each([&](const auto& row) { out.push_back({ row.column_int64(0), { row.column_double(1), row.column_double(2) } }); });
	return out;
}

std::optional<Resolution> known_nearby(db::Database& db, const geo::Point& at) {
	const double latitude = kNearbyM / kMetersPerDegree;
	const double longitude = kNearbyM / (kMetersPerDegree * std::max(kMinCosine, std::cos(at.latitude * std::numbers::pi / 180)));
	return db.prepare(R"sql(
		SELECT place_name, place_address FROM gps_locations
		WHERE place_resolved_at IS NOT NULL
		  AND place_source IN ('places', 'geocode', 'cached')
		  AND lat BETWEEN ? AND ?
		  AND lon BETWEEN ? AND ?
		ORDER BY place_resolved_at DESC
		LIMIT 1)sql")
		.bind_all(at.latitude - latitude, at.latitude + latitude, at.longitude - longitude, at.longitude + longitude)
		.first([](const auto& row) {
			return Resolution{ row.template column_optional<std::string>(0), row.template column_optional<std::string>(1), "cached" };
		});
}

void save(db::Database& db, std::int64_t id, const Resolution& resolution) {
	db.prepare("UPDATE gps_locations SET place_name = ?, place_address = ?, place_source = ?, place_resolved_at = ? WHERE id = ?")
		.bind_all(resolution.name, resolution.address, resolution.source, portus::now_ms() / kMsPerSecond, id).run();
}

}
