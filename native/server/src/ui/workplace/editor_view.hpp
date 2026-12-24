// Domain: web-frontend
#pragma once
//作業場所の追加と編集のフォーム (右の枠)
#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::workplace_screen {

//place が null なら、新しい場所。starts_here なら、開いたらすぐに現在地を入れる
[[nodiscard]] Html editor_view(const portus::Json& place, bool starts_here, bool has_map);

}
