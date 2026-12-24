// Domain: memo-and-diary
#pragma once
//1 日に使ったアプリと、遊んだ Steam のゲームの時間
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::diary {

//前面にあった時間。1 分に満たないものは出さない。何も無ければ null。
//active_minutes (手を動かしていた時間) は、それを記録していない DB では null
[[nodiscard]] portus::Json summarize_apps(db::Database& db, const std::string& date);

//Steam の通算の時間が、その日に増えた分。何も無ければ null
[[nodiscard]] portus::Json summarize_games(db::Database& db, const std::string& date);

}
