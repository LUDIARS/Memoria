// Domain: web-frontend
#pragma once
//Google の地図の鍵を入れる枠。設定 > 連携と、はじめての案内の 5 枚目が使う
#include "ui/screens.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui {

[[nodiscard]] Html maps_key_panel(const Visit& visit);

void add_maps_key_screens(Screens& screens);

}
