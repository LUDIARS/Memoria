// Domain: environment-sensing
#include "weather/forecast.hpp"

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "weather/codes.hpp"
#include "weather/provider.hpp"

namespace memoria::server::weather {

using portus::Json;

namespace {

constexpr std::int64_t kHourMs = 60 * 60 * 1000;
constexpr double kDefaultRainChance = 50;	//％
constexpr double kHourlyRainMm = 0.5;
constexpr double kCurrentRainMm = 0.1;

struct Renamed {
	const char* name;		//こちらでの名前
	const char* source;		//相手の返事での名前
};

//並びの無い項目は空にする
Json series_of(const Json& answer, std::initializer_list<Renamed> columns) {
	Json out = Json::object();
	for (const Renamed& column : columns) {
		const Json& values = answer.at(column.source);
		out.set(column.name, values.is_null() ? Json::array() : values);
	}
	return out;
}

Json current_of(const Json& answer) {
	if (!js::truthy(answer)) return {};
	Json out = Json::object();
	constexpr Renamed kFields[] = { { "time", "time" }, { "temperature", "temperature_2m" }, { "precipitation", "precipitation" }, { "weather_code", "weather_code" } };
	for (const Renamed& field : kFields) {
		if (const Json* value = answer.find(field.source)) out.set(field.name, *value);
	}
	return out;
}

const Json::Array& column(const Json& series, const char* name) {
	const Json& values = series.at(name);
	if (!values.is_array()) throw std::runtime_error(std::string("weather: the forecast has no ") + name);
	return values.items();
}

const Json* element(const Json& series, const char* name, std::size_t at) {
	const Json::Array& values = column(series, name);
	return at < values.size() ? &values[at] : nullptr;
}

Json element_or_null(const Json& series, const char* name, std::size_t at) {
	const Json* value = element(series, name, at);
	return value ? *value : Json();
}

//values[at] ?? 0
double number_or_zero(const Json& series, const char* name, std::size_t at) {
	return js::to_number(element_or_null(series, name, at));
}

}

Json to_json(const Forecast& forecast) {
	return Json::object({
		{ "lat", forecast.at.latitude }, { "lon", forecast.at.longitude }, { "timezone", forecast.timezone },
		{ "current", forecast.current }, { "hourly", forecast.hourly }, { "daily", forecast.daily },
	});
}

Forecast fetch_forecast(const geo::Point& at, const EnvLookup& env, const runtime::StopFlag& stop) {
	const std::string url = provider_base(Provider::open_meteo, env) + "/v1/forecast?" + form_encoded({
		{ "latitude", js::to_string(at.latitude) }, { "longitude", js::to_string(at.longitude) },
		{ "current", "temperature_2m,precipitation,weather_code" },
		{ "hourly", "temperature_2m,precipitation,precipitation_probability,weather_code" },
		{ "daily", "weather_code,temperature_2m_max,temperature_2m_min,precipitation_sum,sunrise,sunset" },
		{ "timezone", "auto" }, { "forecast_days", "2" },
	});
	return read_forecast(ask_provider("open-meteo", url, {}, stop), at);
}

Forecast read_forecast(const Json& answer, const geo::Point& at) {
	const Json& timezone = js::property(answer, "timezone");
	return {
		.at = at,
		.timezone = js::truthy(timezone) ? timezone : Json("UTC"),
		.current = current_of(answer.at("current")),
		.hourly = series_of(answer.at("hourly"), {
			{ "time", "time" }, { "temperature", "temperature_2m" }, { "precipitation", "precipitation" },
			{ "precipitation_probability", "precipitation_probability" }, { "weather_code", "weather_code" },
		}),
		.daily = series_of(answer.at("daily"), {
			{ "time", "time" }, { "weather_code", "weather_code" }, { "temperature_max", "temperature_2m_max" }, { "temperature_min", "temperature_2m_min" },
			{ "precipitation_sum", "precipitation_sum" }, { "sunrise", "sunrise" }, { "sunset", "sunset" },
		}),
	};
}

bool is_raining_now(const Forecast& forecast) {
	if (forecast.current.is_null()) return false;
	return is_rain_code(js::to_number(forecast.current.find("weather_code"))) || js::to_number(forecast.current.find("precipitation")) >= kCurrentRainMm;
}

std::optional<std::string> next_rain_start(const Forecast& forecast, const std::string& date, std::int64_t now_ms, int look_ahead_hours) {
	const std::int64_t horizon = now_ms + look_ahead_hours * kHourMs;
	const Json::Array& times = column(forecast.hourly, "time");
	for (std::size_t at = 0; at < times.size(); ++at) {
		const std::string& time = times[at].as_string();
		const std::optional<std::int64_t> starts_at = js::parse_date(time);
		if (!starts_at || *starts_at < now_ms - kHourMs / 2) continue;		//いまの時間帯の頭は、少し過ぎていても見る
		if (*starts_at > horizon) break;
		if (!time.starts_with(date)) continue;
		if (is_rain_code(number_or_zero(forecast.hourly, "weather_code", at)) || number_or_zero(forecast.hourly, "precipitation", at) >= kHourlyRainMm
			|| number_or_zero(forecast.hourly, "precipitation_probability", at) >= kDefaultRainChance) return time;
	}
	return std::nullopt;
}

Json summarize(const Forecast& forecast, const std::string& date, std::int64_t now_ms) {
	const Json::Array& days = column(forecast.daily, "time");
	const auto found = std::ranges::find(days, Json(date));
	const bool is_known = found != days.end();
	const auto day = static_cast<std::size_t>(found - days.begin());
	const auto of_day = [&](const char* name) { return is_known ? element_or_null(forecast.daily, name, day) : Json(); };

	const Json& current_code = forecast.current.at("weather_code");
	const Description sky = is_known ? describe_code(element(forecast.daily, "weather_code", day)) : describe_code(js::to_number(current_code));
	const bool is_raining = is_raining_now(forecast);
	const std::optional<std::string> next = is_raining ? std::nullopt : next_rain_start(forecast, date, now_ms);
	return Json::object({
		{ "date", date }, { "icon", sky.icon }, { "label", sky.label },
		{ "temp_max", of_day("temperature_max") }, { "temp_min", of_day("temperature_min") }, { "precipitation_sum", of_day("precipitation_sum") },
		{ "is_raining_now", is_raining }, { "next_rain_start", next ? Json(*next) : Json() },
	});
}

}
