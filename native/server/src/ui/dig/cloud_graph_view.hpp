#pragma once
//ワードクラウドの親子の図: いまの雲をまん中に、近い順に 3 重の輪に並べる
#include <portus/json.hpp>

#include "ui/dig/dig_place.hpp"
#include "ui/markup.hpp"

namespace memoria::server::ui::dig_screen {

//graph は /api/wordcloud/:id/graph の応答。押すと、その雲に切り替わる。ほかの雲が無ければ空
[[nodiscard]] Html cloud_graph_view(const portus::Json& graph, const DigPlace& place);

}
