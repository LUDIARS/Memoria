// Domain: web-frontend
#pragma once
//AI 記事の一覧と、開いた記事
#include <portus/json.hpp>

#include "ui/ai/article_place.hpp"
#include "ui/markup.hpp"

namespace memoria::server::ui::ai_screen {

//articles は /api/ai/articles の articles の全部
[[nodiscard]] Html article_list(const ArticlePlace& place, const portus::Json& articles);

//note は、押したあとの知らせ (登録した先へのリンク)
[[nodiscard]] Html article_detail(const ArticlePlace& place, const portus::Json& article, const Html& note);

}
