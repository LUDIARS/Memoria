// Domain: web-frontend
#pragma once
//本棚: 登録した本の一覧と、登録のフォーム
#include <portus/json.hpp>

#include "ui/books/shelf_place.hpp"
#include "ui/markup.hpp"

namespace memoria::server::ui::book_screen {

[[nodiscard]] Html add_form();
//config は /api/books/config。お気に入りは、設定の評価より上の本
[[nodiscard]] Html shelf_view(const Visit& visit, const ShelfPlace& place, const portus::Json& config);

}
