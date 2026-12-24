// Domain: word-clouds
#pragma once
//ワードクラウドの材料になる文書の束。LLM にそのまま渡す
#include <string>
#include <string_view>

#include <portus/json.hpp>

namespace memoria::server::word_clouds {

//ブックマークの一覧 (題名・URL・分類・要約)。先頭の 80 件まで
[[nodiscard]] std::string bookmark_list(const portus::Json& bookmarks);
//1 件のブックマーク。body は保存したページの本文 (無ければ空)
[[nodiscard]] std::string single_bookmark(const portus::Json& bookmark, std::string_view body);
//ディグの結果の出典。先頭の 30 件まで。出典が無ければ空
[[nodiscard]] std::string dig_sources(const portus::Json& result);

}
