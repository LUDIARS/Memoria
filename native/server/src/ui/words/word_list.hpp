#pragma once
//ワードクラウドの語の並び。大きさは重みで決まり、押すと「ディグる・辞書に登録・今後出さない」の窓が開く
#include <set>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/visit.hpp"

namespace memoria::server::ui {

//words は API のワードクラウドの result.words ([{ word, weight, kept, sources, reason }])。
//「今後出さない」と決めた語は除く。source は元になったものの題で、ディグるときの下書きに使う
[[nodiscard]] Html word_list(const Visit& visit, const portus::Json& words, std::string_view source);

//「今後出さない」と決めた語。小文字
[[nodiscard]] std::set<std::string> hidden_words(const Visit& visit);

}
