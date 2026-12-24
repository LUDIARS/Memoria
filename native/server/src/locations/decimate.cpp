// Domain: location-and-presence
#include "locations/decimate.hpp"

#include "geo/distance.hpp"

namespace memoria::server::locations {

using portus::Json;

Json decimate(const Json& points, double min_distance_m, double limit) {
	const auto point_of = [](const Json& row) { return geo::Point{ row.at("lat").as_number(), row.at("lon").as_number() }; };
	Json::Array kept;
	for (const Json& point : points.items()) {
		if (kept.empty()) {
			kept.push_back(point);
			continue;
		}
		if (!(geo::meters_between(point_of(kept.back()), point_of(point)) >= min_distance_m)) continue;
		kept.push_back(point);
		if (static_cast<double>(kept.size()) >= limit) break;
	}
	return Json(std::move(kept));
}

}
