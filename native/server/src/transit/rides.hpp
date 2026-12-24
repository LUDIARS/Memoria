// Domain: transit-rides
#pragma once
//乗った電車やバスの記録 (transit_rides)
#include <cstdint>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::transit {

//手で入れた記録。body は画面が送る形で、駅の名前 2 つは確かめてから渡す。入れた行の番号
std::int64_t add_ride(db::Database& db, const portus::Json& body);
//その日 (乗った時刻、無ければ記録した時刻) の分を古い順
[[nodiscard]] portus::Json rides_of_date(db::Database& db, const std::string& date);
//新しく記録した順
[[nodiscard]] portus::Json recent_rides(db::Database& db, double limit);
//消した行の数
std::int64_t remove_ride(db::Database& db, double id);

}
