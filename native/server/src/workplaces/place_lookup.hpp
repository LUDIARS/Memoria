// Domain: location-and-presence
#pragma once
//緯度と経度から、場所の名前と住所を調べる (OpenStreetMap の Nominatim か、同じ形の API)
#include <portus/json.hpp>

#include "geo/distance.hpp"
#include "runtime/stop.hpp"
#include "settings/store.hpp"

namespace memoria::server::workplaces {

//宛先は設定の places.api.url。失敗は std::exception で、相手に返す文が入る
[[nodiscard]] portus::Json look_up_place(const settings::Values& values, const geo::Point& at, const runtime::StopFlag& stop);

}
