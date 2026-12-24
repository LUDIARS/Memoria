// Domain: web-frontend
#pragma once
//画面: データベース > 天気
#include "ui/screens.hpp"

namespace memoria::server::ui {

namespace weather_screen {

inline constexpr const char* kPath = "/ui/database/weather";

}

void add_weather_screens(Screens& screens);

}
