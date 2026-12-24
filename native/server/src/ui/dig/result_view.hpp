// Domain: web-frontend
#pragma once
//1 つの調べもの: 調査中は届いた所から (検索結果 → AI の下見)、済んだらまとめ・語の図・集めた記事
#include <portus/json.hpp>

#include "ui/dig/dig_place.hpp"
#include "ui/markup.hpp"

namespace memoria::server::ui::dig_screen {

//session は API の 1 件 (何も開いていなければ null)、history は一覧
[[nodiscard]] Html result_part(const Visit& visit, const DigPlace& place, const portus::Json& session, const portus::Json& history);

}
