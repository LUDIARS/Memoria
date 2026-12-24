// Domain: activity-tracking
#pragma once
//その日に遊んだゲーム。Steam の控えと、ゲームに分類したアプリの控えを合わせる
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::activity {

//date はこの PC の時間帯の日付。新しい順
[[nodiscard]] portus::Json games_on(db::Database& db, const std::string& date);

}
