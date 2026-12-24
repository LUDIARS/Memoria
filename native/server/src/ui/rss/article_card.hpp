// Domain: web-frontend
#pragma once
//記事 1 本の札
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::rss_screen {

//札の出ている一覧。既読とスターを押したあと、同じ所をもう一度作るのに使う
struct CardPlace {
	std::string_view view;
	std::size_t offset = 0;
	std::int64_t now_ms = 0;
};

//article は /api/rss/articles の 1 つ (フィードの題と種類が付いている)
[[nodiscard]] Html article_card(const portus::Json& article, const CardPlace& place);

}
