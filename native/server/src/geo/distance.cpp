// Domain: native-foundation
#include "geo/distance.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace memoria::server::geo {

namespace {

double radians(double degrees) {
	return degrees * std::numbers::pi / 180;
}

}

double meters_between(const Point& a, const Point& b, double earth_radius_m) {
	const double latitude = std::sin(radians(b.latitude - a.latitude) / 2);
	const double longitude = std::sin(radians(b.longitude - a.longitude) / 2);
	const double h = latitude * latitude + std::cos(radians(a.latitude)) * std::cos(radians(b.latitude)) * longitude * longitude;
	return 2 * earth_radius_m * std::asin(std::min(1.0, std::sqrt(h)));
}

}
