// Domain: environment-sensing
#pragma once
//いくつもの予報から「本当に雨か」を決める (weather.will_rain)
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "weather/deps.hpp"
#include "weather/ensemble.hpp"

namespace memoria::server::weather {

inline constexpr const char* kWillRainDomain = "weather.will_rain";

struct RainQuestion {
	std::string place;
	std::string date;
	std::vector<EnsembleHour> hours;
	int month = 0;
	double agreement_threshold = 0;
};

struct RainVerdict {
	std::optional<portus::Json> will_rain;		//ルールの出力のまま。手で書いたルールには、項目の無いものがあり得る
	bool is_rain = false;
	std::optional<EnsembleHour> onset;			//雨になり始める時間帯
	bool is_by_rule = false;
	bool needs_review = true;
	std::string rationale;
	std::int64_t decision_id = 0;
};

[[nodiscard]] RainVerdict judge_rain(const WeatherDeps& deps, const RainQuestion& question);

//ルールが見る値
[[nodiscard]] portus::Json rain_features(const std::vector<EnsembleHour>& hours, int month);

}
