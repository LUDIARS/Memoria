// Domain: web-frontend
#pragma once
//開いたブックマーク 1 件の見た目 (右の枠)
#include <string>

#include "ui/bookmarks/list_place.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::bookmark_screen {

//無い番号なら空。note は、押した操作の結果を中に出すとき
[[nodiscard]] Html detail_view(const Visit& visit, const ListPlace& place, const Html& note = {});

}
