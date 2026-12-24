// Domain: environment-sensing
#pragma once
//いくつもの予報を 1 時間ごとに突き合わせる (server/weather/ensemble.ts)
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "weather/sources.hpp"

namespace memoria::server::weather {

struct EnsembleHour {
	std::string hour;		//"2026-06-09T14:00"
	int rain_votes = 0;
	int total_votes = 0;
	double agreement = 0;	//rain_votes / total_votes
	std::optional<double> average_chance = {};		//降水確率を出した相手だけの平均 (％)
	std::optional<double> max_amount_mm = {};
	std::vector<std::string> rainy_sources = {};
};

//時刻の順に並ぶ
[[nodiscard]] std::vector<EnsembleHour> aggregate(const std::vector<SourceForecast>& forecasts);
//date の日の、これからの時間帯 (30 分前に始まったものまで)
[[nodiscard]] std::vector<EnsembleHour> hours_for_day(const std::vector<EnsembleHour>& hours, const std::string& date, std::int64_t now_ms);
//一致率が threshold 以上になる最初の時間帯。無ければ nullptr
[[nodiscard]] const EnsembleHour* rain_onset(const std::vector<EnsembleHour>& hours, double threshold);

[[nodiscard]] portus::Json to_json(const std::vector<EnsembleHour>& hours);

}
