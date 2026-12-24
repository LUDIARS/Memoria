// Domain: clever-search
#pragma once
//横断検索の言葉のそろえ方
#include <string>
#include <string_view>
#include <vector>

namespace memoria::server::clever_search {

//全角と半角・大文字と小文字・空白の違いを無くしたもの。覚えておいた結果を引く鍵にもなる
[[nodiscard]] std::string normalize_query(std::string_view text);
//空白で分けた言葉。全部を含む記録だけが当たる
[[nodiscard]] std::vector<std::string> terms_of(std::string_view normalized_query);

}
