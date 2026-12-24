// Domain: web-frontend
#pragma once
//ブックマークの一覧の見た目
#include "ui/bookmarks/list_place.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::bookmark_screen {

[[nodiscard]] Html list_view(const Visit& visit, const ListPlace& place);

}
