#pragma once
//緯度と経度から、場所の名前と住所を調べる (OpenStreetMap の Nominatim か、同じ形の API)
#include <expected>
#include <string>

#include <portus/json.hpp>

#include "geo/distance.hpp"
#include "runtime/stop.hpp"
#include "settings/store.hpp"

namespace memoria::server::workplaces {

//宛先は設定の places.api.url。失敗は相手に返す文
[[nodiscard]] std::expected<portus::Json, std::string> look_up_place(const settings::Values& values, const geo::Point& at, const runtime::StopFlag& stop);

}
