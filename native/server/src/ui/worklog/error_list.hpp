// Domain: web-frontend
#pragma once
//失敗の記録。サーバに残っているものと、このブラウザの画面で起きたもの (page-errors.js)
#include <portus/http.hpp>

#include "ui/visit.hpp"

namespace memoria::server::ui::worklog_screen {

[[nodiscard]] portus::Reply show_errors(Visit& visit);

}
