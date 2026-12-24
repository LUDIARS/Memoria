// Domain: transit-rides
#pragma once
//その場所にある駅 (server/lib/transit-detect.ts の lookupNearestStation)
#include <optional>
#include <string>

#include "db/schema/schema.hpp"
#include "geo/distance.hpp"

namespace memoria::server::transit {

struct NearbyStation {
	std::string name;
	std::string line;
	double distance_m = 0;		//メートルの整数
};

//50m 以内でいちばん近い駅。改札を出て歩き出すまでのずれを許す幅
[[nodiscard]] std::optional<NearbyStation> nearest_station(db::Database& db, const geo::Point& at);

}
