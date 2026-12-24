// Domain: web-frontend
#pragma once
//今日の天気の枠
#include <string_view>

#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::weather_screen {

//開いたあとに address から取りに行く、空の枠
[[nodiscard]] Html today_waiting(std::string_view address);
//card は /api/weather/today の応答
[[nodiscard]] Html today_view(const portus::Json& card);
//天気を出せないときの枠
[[nodiscard]] Html today_failure(std::string_view reason);

}
