// Domain: web-frontend
#pragma once
//AI 記事のタグ: 分類ごとの色の印と、日付とタグで絞り込む欄
#include <string>

#include <portus/json.hpp>

#include "ui/ai/article_place.hpp"
#include "ui/markup.hpp"

namespace memoria::server::ui::ai_screen {

//押すとそのタグで絞り込む。分類の順に並べる
[[nodiscard]] Html tag_links(const portus::Json& tags);

//counted は /api/ai/tags の応答
[[nodiscard]] Html article_filter(const ArticlePlace& place, const portus::Json& counted);

}
