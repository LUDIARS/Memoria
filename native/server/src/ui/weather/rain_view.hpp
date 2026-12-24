// Domain: web-frontend
#pragma once
//雨の確かめ (場所ごとの判断)・自分で可否を付ける判断・予報の突き合わせの表
#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::weather_screen {

//briefing は /api/weather/briefing の応答。まだ確かめていなければ null
[[nodiscard]] Html rain_part(const portus::Json& briefing);
//decisions は /api/blackbox/decisions の items
[[nodiscard]] Html review_part(const portus::Json& decisions);
//ensemble は /api/weather/ensemble の応答。まだ取っていなければ null
[[nodiscard]] Html ensemble_part(const portus::Json& ensemble);

}
