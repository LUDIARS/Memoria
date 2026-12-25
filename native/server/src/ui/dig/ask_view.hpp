// Domain: web-frontend
#pragma once
//ディグの上の部分: テーマの一覧・調べたいことの欄・前の調べもの
#include <portus/json.hpp>

#include "ui/dig/dig_place.hpp"
#include "ui/markup.hpp"

namespace memoria::server::ui::dig_screen {

//左の、テーマの一覧
[[nodiscard]] Html theme_side(const Visit& visit, const DigPlace& place);

//調べたいことの欄。番地の word (語の窓の「ディグる」) があれば、下書きを入れておく。session は開いている調べもの (無ければ null)
[[nodiscard]] Html ask_form(const Visit& visit, const DigPlace& place, const portus::Json& session);

//前の調べもの。history は /api/dig の応答の items
[[nodiscard]] Html history_part(const Visit& visit, const portus::Json& history, const DigPlace& place);

}
