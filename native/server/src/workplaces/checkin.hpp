// Domain: location-and-presence
#pragma once
//いまいる作業場所を決めて、設定 (workplace.current.*) に残す
#include <cstdint>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"
#include "geo/distance.hpp"

namespace memoria::server::workplaces {

//位置から。どの場所でもなければ、いまの場所を空にする
[[nodiscard]] portus::Json check_in_by_position(db::Database& db, const geo::Point& at, std::int64_t now_ms);
//WiFi の名前から。登録が無くても、有線で繋がっていれば自宅とみなす。どちらでもなければ、いまの場所を変えない
[[nodiscard]] portus::Json check_in_by_wifi(db::Database& db, const std::string& ssid, bool is_wired, std::int64_t now_ms);

}
