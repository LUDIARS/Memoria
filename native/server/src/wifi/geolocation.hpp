// Domain: location-and-presence
#pragma once
//周りの WiFi の機器から、いまの場所を Google に聞く (Geolocation API)
#include <string>
#include <vector>

#include "config.hpp"
#include "geo/distance.hpp"
#include "runtime/stop.hpp"
#include "wifi/access_points.hpp"

namespace memoria::server::wifi {

struct Position {
	geo::Point at;
	double accuracy_m = 0;
};

//失敗したら std::runtime_error
[[nodiscard]] Position geolocate(const EnvLookup& env, const std::string& api_key, const std::vector<AccessPoint>& points, const runtime::StopFlag& stop);

}
