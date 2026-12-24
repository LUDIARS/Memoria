// Domain: web-frontend
#pragma once
//語の関係の図の並べ方。力学の計算を決まった回数だけ回す (30 語なので、1 ミリ秒ほどで終わる)
#include <vector>

#include "ui/dig/word_graph.hpp"

namespace memoria::server::ui::dig_screen {

//文字の大きさ・折り返し・形の大きさを決める。前の調べものにつながる語には「↪」を付ける
void fit_labels(std::vector<WordNode>& nodes);

//重ならず、線で結んだ語が近くなるように置く
void arrange(WordGraph& graph);

}
