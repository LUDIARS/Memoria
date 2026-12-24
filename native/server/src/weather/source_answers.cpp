// Domain: environment-sensing
#include "weather/source_answers.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <string_view>

#include <lapilli/js_math.hpp>

#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"
#include "js/text.hpp"
#include "weather/codes.hpp"

namespace memoria::server::weather {

using portus::Json;

namespace {

constexpr double kRainMm = 0.1;		//これだけ降る予報なら、天気の番号に関わらず雨

std::optional<double> number_or_none(const Json& value) {
	if (!value.is_number()) return std::nullopt;
	return value.as_number();
}

std::optional<double> number_at(const Json& values, std::size_t at) {
	return at < values.items().size() ? number_or_none(values.items()[at]) : std::nullopt;
}

HourPoint point_of(std::string time, bool is_rainy_sky, std::optional<double> chance, std::optional<double> amount_mm) {
	return { std::move(time), is_rainy_sky || amount_mm.value_or(0) >= kRainMm, chance, amount_mm };
}

//時刻が文字列でない点があれば、その相手の返事の全体を読めなかったことにする
const std::string& time_text(const Json& time) {
	if (!time.is_string()) throw std::runtime_error("the forecast has a point without time");
	return time.as_string();
}

//この PC の時間帯の "2026-06-09T14:00"
std::string local_hour(std::int64_t epoch_ms) {
	const js::LocalTime local = js::local_time(epoch_ms);
	char text[40];
	std::snprintf(text, sizeof text, "%d-%02d-%02dT%02d:00", local.year, local.month, local.day, local.hour);
	return text;
}

bool is_rain_symbol(std::string_view symbol) {
	constexpr std::string_view kWords[] = { "rain", "sleet", "drizzle", "thunder" };
	return std::ranges::any_of(kWords, [symbol](std::string_view word) { return symbol.find(word) != std::string_view::npos; });
}

//雷・霧雨・雨。雪 (6xx) は入れない
bool is_rain_id(const Json& id) {
	return id.is_number() && id.as_number() >= 200 && id.as_number() < 600;
}

const Json& first_of(const Json& values) {
	static const Json kNone;
	return values.items().empty() ? kNone : values.items().front();
}

}

std::vector<HourPoint> read_open_meteo(const Json& answer) {
	const Json& hourly = js::property(answer, "hourly");
	std::vector<HourPoint> points;
	const Json::Array& times = hourly.at("time").items();
	for (std::size_t at = 0; at < times.size(); ++at) {
		const std::optional<double> code = number_at(hourly.at("weather_code"), at);
		points.push_back(point_of(time_text(times[at]), code && is_rain_code(*code), number_at(hourly.at("precipitation_probability"), at), number_at(hourly.at("precipitation"), at)));
	}
	return points;
}

std::vector<HourPoint> read_metno(const Json& answer) {
	std::vector<HourPoint> points;
	for (const Json& step : js::property(answer, "properties").at("timeseries").items()) {
		const Json& hour = js::property(step, "data").at("next_1_hours");
		if (!js::truthy(hour)) continue;		//何日も先は 6 時間ごとになる。粗いので使わない
		const std::optional<std::int64_t> starts_at = js::parse_date(time_text(step.at("time")));
		if (!starts_at) throw std::runtime_error("the forecast has a point without time");
		const Json& details = hour.at("details");
		points.push_back(point_of(local_hour(*starts_at), is_rain_symbol(hour.at("summary").at("symbol_code").as_string()),
			number_or_none(details.at("probability_of_precipitation")), number_or_none(details.at("precipitation_amount"))));
	}
	return points;
}

std::vector<HourPoint> read_openweathermap(const Json& answer) {
	constexpr double kMaxDateSeconds = 8.64e12;		//JS の Date に収まる範囲
	std::vector<HourPoint> points;
	for (const Json& entry : js::property(answer, "list").items()) {
		const Json& at = js::property(entry, "dt");
		if (!at.is_number() || std::abs(at.as_number()) > kMaxDateSeconds) throw std::runtime_error("the forecast has a point without time");
		std::optional<double> chance = number_or_none(entry.at("pop"));
		if (chance) chance = lapilli::js_math::js_round(*chance * 100);
		points.push_back(point_of(local_hour(static_cast<std::int64_t>(at.as_number() * 1000)), is_rain_id(first_of(entry.at("weather")).at("id")), chance, number_or_none(entry.at("rain").at("3h"))));
	}
	return points;
}

std::vector<HourPoint> read_weatherapi(const Json& answer) {
	constexpr std::size_t kMinuteLength = 16;		//"2026-06-09T14:00"
	std::vector<HourPoint> points;
	for (const Json& day : js::property(answer, "forecast").at("forecastday").items()) {
		for (const Json& hour : js::property(day, "hour").items()) {
			std::string time = time_text(js::property(hour, "time"));
			if (const std::size_t space = time.find(' '); space != std::string::npos) time[space] = 'T';
			points.push_back(point_of(js::slice_units(time, kMinuteLength), hour.at("will_it_rain") == Json(1), number_or_none(hour.at("chance_of_rain")), number_or_none(hour.at("precip_mm"))));
		}
	}
	return points;
}

}
