// Domain: web-frontend
#pragma once
//天気を見る場所と、予報サイトの鍵の設定 (右の枠)
#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::weather_screen {

//config は /api/weather/config、sources は /api/weather/sources の応答
[[nodiscard]] Html settings_view(const portus::Json& config, const portus::Json& sources);

}
