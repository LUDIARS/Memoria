// Domain: web-frontend
#pragma once
//その日のサーバの動き・ディグ・ゲーム
#include <portus/http.hpp>

#include "ui/visit.hpp"

namespace memoria::server::ui::worklog_screen {

[[nodiscard]] portus::Reply show_server_events(Visit& visit);
[[nodiscard]] portus::Reply show_digs(Visit& visit);
[[nodiscard]] portus::Reply show_games(Visit& visit);

}
