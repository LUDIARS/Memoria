// Domain: web-frontend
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

//ディグの画面の語。開いているものをそのままにして、下書きだけを入れられる
struct WordPlace {
	std::string source;			//元になったものの題
	std::string dig_screen;		//「ディグる」で戻る、ディグの画面の番地。空なら、何も開いていない画面
	std::string cloud;			//ワードクラウドの番号。空でなければ「この雲とつないで登録」も出る
};
[[nodiscard]] Html word_list(const Visit& visit, const portus::Json& words, const WordPlace& place);

//語の窓を開く番地
[[nodiscard]] std::string word_address(std::string_view word, const WordPlace& place);

//「今後出さない」と決めた語 (小文字)
[[nodiscard]] std::set<std::string> hidden_words(const Visit& visit);

}
