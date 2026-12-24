// Domain: web-frontend
#pragma once
//天気の画面の中で使う、短い言い換え
#include <string>
#include <string_view>

#include <portus/json.hpp>

namespace memoria::server::ui::weather_screen {

//"2026-01-02T03:04" → "03:04"
[[nodiscard]] std::string hour_text(std::string_view time);
//WMO の天気の番号の絵。無いか、知らない番号なら 🌡
[[nodiscard]] std::string_view icon_of(const portus::Json& weather_code);

}
