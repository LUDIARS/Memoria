// Domain: web-frontend
#pragma once
//ワードクラウドの親子。どの語から次の雲を作ったかを、字下げした木で見せる
//(前の画面は丸を 3 重の輪に並べていたが、名前が重なり、外の輪が切れていた)
#include <portus/json.hpp>

#include "ui/dig/dig_place.hpp"
#include "ui/markup.hpp"

namespace memoria::server::ui::dig_screen {

//graph は /api/wordcloud/:id/graph の応答。押すと、その雲に切り替わる。ほかの雲が無ければ空
[[nodiscard]] Html cloud_tree_view(const portus::Json& graph, const DigPlace& place);

}
