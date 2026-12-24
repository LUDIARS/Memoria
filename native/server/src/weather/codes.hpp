// Domain: environment-sensing
#pragma once
//天気の番号 (WMO) の読み方 (server/lib/weather.ts の describeCode)
#include <string>

#include <portus/json.hpp>

namespace memoria::server::weather {

struct Description {
	std::string icon;
	std::string label;
};

//霧雨・雨・にわか雨・雷雨。雪は入らない
[[nodiscard]] bool is_rain_code(double code);

[[nodiscard]] Description describe_code(double code);
//予報に入っていた値のまま。番号が無い (nullptr か null) ときの文も Node 版と同じ
[[nodiscard]] Description describe_code(const portus::Json* code);

}
