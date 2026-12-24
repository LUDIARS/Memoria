// Domain: memo-and-diary
#pragma once
//日記の「天気」の節。その日に取ってあった予報 (weather_snapshots) のうち、いちばん新しいものから作る
#include <string>

#include "db/schema/schema.hpp"

namespace memoria::server::diary {

//予報が無ければ空。中身が読めなければ例外
[[nodiscard]] std::string weather_section(db::Database& db, const std::string& date);

}
