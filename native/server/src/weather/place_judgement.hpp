// Domain: environment-sensing
#pragma once
//その曜日に行きそうな場所を決める (weather.likely_place)
#include <cstdint>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "geo/distance.hpp"
#include "weather/deps.hpp"

namespace memoria::server::weather {

inline constexpr const char* kLikelyPlaceDomain = "weather.likely_place";

struct VisitedPlace {
	std::string name;
	geo::Point at;
	std::int64_t visits = 0;		//その曜日に、半径の中にいた位置の記録の数
};

struct PlacesVerdict {
	std::vector<std::string> names;
	bool is_by_rule = false;
	std::string rationale;
};

//weekday は 0 = 日曜
[[nodiscard]] PlacesVerdict judge_likely_places(const WeatherDeps& deps, int weekday, const std::vector<VisitedPlace>& candidates);

}
