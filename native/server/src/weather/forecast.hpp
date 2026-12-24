// Domain: environment-sensing
#pragma once
//Open-Meteo の予報 (server/lib/weather.ts): 今・1 時間ごと (今日と明日)・日ごと。項目は JSON のまま持ち、DB にも画面にもそのまま出す
#include <cstdint>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "config.hpp"
#include "geo/distance.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::weather {

struct Forecast {
	geo::Point at;
	portus::Json timezone;
	portus::Json current;		//{ time, temperature, precipitation, weather_code }。無ければ null
	portus::Json hourly;		//{ time: [], temperature: [], precipitation: [], precipitation_probability: [], weather_code: [] }
	portus::Json daily;			//{ time: [], weather_code: [], temperature_max: [], temperature_min: [], precipitation_sum: [], sunrise: [], sunset: [] }
};

[[nodiscard]] portus::Json to_json(const Forecast& forecast);

//Open-Meteo へ聞く。失敗は std::exception
[[nodiscard]] Forecast fetch_forecast(const geo::Point& at, const EnvLookup& env, const runtime::StopFlag& stop);
//相手の返事を上の形にする
[[nodiscard]] Forecast read_forecast(const portus::Json& answer, const geo::Point& at);

[[nodiscard]] bool is_raining_now(const Forecast& forecast);

inline constexpr int kDefaultLookAheadHours = 12;
//date の日のうち、これから look_ahead_hours 時間の間で最初に雨になる時刻 ("2026-05-14T09:00")
[[nodiscard]] std::optional<std::string> next_rain_start(const Forecast& forecast, const std::string& date, std::int64_t now_ms, int look_ahead_hours = kDefaultLookAheadHours);

//天気のカードに出すまとめ
[[nodiscard]] portus::Json summarize(const Forecast& forecast, const std::string& date, std::int64_t now_ms);

}
