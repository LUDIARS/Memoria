#pragma once
//地球の上の 2 点の距離
namespace memoria::server::geo {

struct Point {
	double latitude = 0;
	double longitude = 0;
};

//haversine の式。メートル
[[nodiscard]] double meters_between(const Point& a, const Point& b);

}
