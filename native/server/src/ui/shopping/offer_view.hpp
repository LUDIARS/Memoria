// Domain: web-frontend
#pragma once
//見つけた品の札と、検索の結果・今日のお買い得
#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::shopping_screen {

//found は /api/shopping/search の応答
[[nodiscard]] Html search_result(const portus::Json& found);

//まだ集めていなければ digest は null
[[nodiscard]] Html today_deals(const portus::Json& digest);

}
