// Domain: web-frontend
#pragma once
//1 つのワードクラウド: まとめ・関連ページ・親子の図・語の並び・自分で入れた語で掘る欄
#include "ui/dig/dig_place.hpp"
#include "ui/markup.hpp"

namespace memoria::server::ui::dig_screen {

//開いている雲 (place.cloud)。無ければ空の枠
[[nodiscard]] Html cloud_part(const Visit& visit, const DigPlace& place);

}
