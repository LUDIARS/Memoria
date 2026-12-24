// Domain: transit-rides
#pragma once
//駅との距離に使う、地球の大きさ
#include "geo/distance.hpp"

namespace memoria::server::transit {

//Node 版の乗り換えの処理は、位置の圧縮 (geo::kEarthRadiusM) と違う値を使っている
inline constexpr double kEarthRadiusM = 6'371'000;

[[nodiscard]] inline double distance_m(const geo::Point& a, const geo::Point& b) {
	return geo::meters_between(a, b, kEarthRadiusM);
}

}
