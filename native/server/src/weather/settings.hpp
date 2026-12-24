// Domain: environment-sensing
#pragma once
//天気の設定 (server/weather/config.ts): 使う相手と鍵、雨とみなす一致率、朝の知らせ
#include <string>
#include <vector>

#include "settings/store.hpp"
#include "weather/sources.hpp"

namespace memoria::server::weather {

struct BriefingSettings {
	bool is_enabled = true;
	int hour = 7;
	bool notify_when_clear = false;
};

struct WeatherSettings {
	std::vector<std::string> source_ids;
	SourceKeys keys;
	double agreement_threshold = 0;		//0〜1
	BriefingSettings briefing;
};

[[nodiscard]] WeatherSettings weather_settings(const settings::Values& values);

}
