// Domain: transit-rides
#include "transit/nearest_station.hpp"

#include <cmath>
#include <numbers>

#include "transit/earth.hpp"

namespace memoria::server::transit {

namespace {

constexpr double kStationRadiusM = 50;
constexpr double kBoxHalfSizeM = kStationRadiusM * 4;		//緯度と経度で粗く絞る幅。索引が効くように、ここだけ SQL で見る
constexpr double kMetersPerDegree = 111'000;

}

std::optional<NearbyStation> nearest_station(db::Database& db, const geo::Point& at) {
	const double latitude = kBoxHalfSizeM / kMetersPerDegree;
	const double longitude = kBoxHalfSizeM / (kMetersPerDegree * std::cos(at.latitude * std::numbers::pi / 180));
	std::optional<NearbyStation> best;
	db.prepare("SELECT name, line, lat, lon FROM stations WHERE lat BETWEEN ? AND ? AND lon BETWEEN ? AND ?")
		.bind_all(at.latitude - latitude, at.latitude + latitude, at.longitude - longitude, at.longitude + longitude).for_each([&](const auto& row) {
			const double distance = distance_m(at, { row.column_double(2), row.column_double(3) });
			if (distance > kStationRadiusM || (best && distance >= best->distance_m)) return;
			best = NearbyStation{ row.column_text(0), row.column_text(1), distance };
		});
	if (best) best->distance_m = std::round(best->distance_m);
	return best;
}

}
