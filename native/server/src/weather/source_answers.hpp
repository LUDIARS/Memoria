// Domain: environment-sensing
#pragma once
//4 つの相手の返事 (JSON) を、1 時間ごとの点に直す。形が違えば std::exception
#include <vector>

#include <portus/json.hpp>

#include "weather/sources.hpp"

namespace memoria::server::weather {

[[nodiscard]] std::vector<HourPoint> read_open_meteo(const portus::Json& answer);
[[nodiscard]] std::vector<HourPoint> read_metno(const portus::Json& answer);
[[nodiscard]] std::vector<HourPoint> read_openweathermap(const portus::Json& answer);
[[nodiscard]] std::vector<HourPoint> read_weatherapi(const portus::Json& answer);

}
