// Domain: daily-briefing
#include <cmath>
#include <cstddef>
#include <optional>
#include <stdexcept>

#include <lapilli/js_math.hpp>
#include <portus/text.hpp>

#include "briefing/clock_text.hpp"
#include "briefing/sections.hpp"
#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"
#include "weather/codes.hpp"

namespace memoria::server::briefing {

using lapilli::js_math::js_round;
using portus::Json;

namespace {

constexpr std::size_t kHoursAhead = 3;
constexpr std::int64_t kHalfHourMs = 30 * 60 * 1000;

std::string degrees(double temperature) {
	return js::to_string(js_round(temperature)) + "℃";
}

Section next_hours(const weather::Forecast& forecast, std::int64_t now_ms) {
	const Json::Array& times = forecast.hourly.at("time").items();
	const auto starts_at = [&](std::size_t at) { return js::parse_date(times[at].as_string()); };
	const auto value = [&](const char* column, std::size_t at) -> Json {
		const Json::Array& values = forecast.hourly.at(column).items();
		return at < values.size() ? values[at] : Json();
	};

	//いまの時間帯の頭は、少し過ぎていても載せる。全部が過ぎていれば先頭から
	std::size_t first = 0;
	while (first < times.size() && starts_at(first).value_or(0) < now_ms - kHalfHourMs) ++first;
	if (first == times.size()) first = 0;

	std::vector<std::string> lines;
	for (std::size_t at = first; at < times.size() && lines.size() < kHoursAhead; ++at) {
		const std::optional<std::int64_t> start = starts_at(at);
		if (!start) continue;
		const weather::Description sky = weather::describe_code(js::to_number(value("weather_code", at)));
		const Json temperature = value("temperature", at);
		const Json chance = value("precipitation_probability", at);
		const std::string line = two_digits(js::local_time(*start).hour) + "時　" + sky.icon + " " + sky.label + "　"
			+ (temperature.is_number() ? degrees(temperature.as_number()) : "--") + "　" + (chance.is_number() ? "☔" + js::to_string(chance) + "%" : "");
		lines.emplace_back(portus::ecma_trim(line));
	}
	if (lines.empty()) lines.emplace_back("（時間別予報を取得できませんでした）");
	return { "weather_3h", "🕒 これから3時間の天気", std::move(lines) };
}

Section current_sky(const Json& current) {
	constexpr const char* kKey = "weather_now";
	constexpr const char* kHeading = "📍 現在地の天気";
	if (current.is_null()) return { kKey, kHeading, { "（現在の天気を取得できませんでした）" } };
	const Json& rain = current.at("precipitation");
	if (!rain.is_number()) throw std::runtime_error("open-meteo: no current precipitation");
	const weather::Description sky = weather::describe_code(current.find("weather_code"));
	return { kKey, kHeading, { sky.icon + " " + sky.label + "　" + degrees(js::to_number(current.find("temperature"))) + "　降水 " + lapilli::js_math::js_to_fixed(rain.as_number(), 1) + "mm" } };
}

}

std::vector<Section> weather_sections(const weather::Forecast& forecast, std::int64_t now_ms) {
	return { next_hours(forecast, now_ms), current_sky(forecast.current) };
}

}
