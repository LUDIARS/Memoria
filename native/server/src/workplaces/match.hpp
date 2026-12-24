// Domain: location-and-presence
#pragma once
//いまいる作業場所を、位置・WiFi の名前・有線の接続から当てる。places は work_locations の行の並び
#include <string_view>

#include <portus/json.hpp>

#include "geo/distance.hpp"

namespace memoria::server::workplaces {

struct Nearest {
	const portus::Json* place = nullptr;		//無ければ nullptr
	double distance_m = 0;
};

//場所ごとの半径 (無ければ default_radius_m) の中に入る、いちばん近い場所
[[nodiscard]] Nearest nearest_place(const portus::Json& places, const geo::Point& at, double default_radius_m, double earth_radius_m = geo::kEarthRadiusM);
//WiFi の名前を登録してある場所。英字の大文字と小文字は区別しない。無ければ nullptr
[[nodiscard]] const portus::Json* place_with_wifi(const portus::Json& places, std::string_view ssid);
//自宅の印の付いた場所。無ければ nullptr
[[nodiscard]] const portus::Json* home_place(const portus::Json& places);

}
