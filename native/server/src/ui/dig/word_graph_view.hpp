// Domain: web-frontend
#pragma once
//語の関係の図を SVG にする
#include <set>
#include <string>

#include <portus/json.hpp>

#include "ui/dig/dig_place.hpp"
#include "ui/markup.hpp"

namespace memoria::server::ui::dig_screen {

//session は API の 1 件、history は一覧。前の調べものにつながる語を押すとそれを開き、ほかの語は語の窓を開く。語が無ければ空
[[nodiscard]] Html word_graph_view(const portus::Json& session, const portus::Json& history, const std::set<std::string>& hidden, const DigPlace& place);

}
