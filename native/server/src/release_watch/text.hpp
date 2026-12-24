// Domain: release-watch
#pragma once
//更新の説明の文を整える
#include <string>
#include <string_view>

namespace memoria::server::release_watch {

//HTML の札を外す。実体参照 (&lt; など、よく出る 6 つだけ) は先に 1 度だけ戻す。段落と <br> は改行になる
[[nodiscard]] std::string strip_html(std::string_view html);

//3 つ以上続く改行を 2 つに詰め、前後の空白を除く
[[nodiscard]] std::string close_up_lines(std::string_view text);

//文の中に word (小文字の英字) があるか。大文字と小文字は区別しない
[[nodiscard]] bool contains_word(std::string_view text, std::string_view word);

}
