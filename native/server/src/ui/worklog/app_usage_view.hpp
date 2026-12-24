// Domain: web-frontend
#pragma once
//その日に使ったアプリの時間・仕事の時間と、最近遊んだ Steam のゲーム
#include <portus/http.hpp>

#include "ui/visit.hpp"

namespace memoria::server::ui::worklog_screen {

[[nodiscard]] portus::Reply show_app_usage(Visit& visit);
[[nodiscard]] portus::Reply sample_steam(Visit& visit);
[[nodiscard]] portus::Reply resolve_steam_names(Visit& visit);

}
