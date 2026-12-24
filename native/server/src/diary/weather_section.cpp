// Domain: memo-and-diary
#include "diary/weather_section.hpp"

#include <algorithm>
#include <cstddef>
#include <stdexcept>

#include <lapilli/js_math.hpp>
#include <portus/json.hpp>

#include "db/json_row.hpp"
#include "diary/stored_time.hpp"
#include "js/coerce.hpp"
#include "weather/codes.hpp"

namespace memoria::server::diary {

using portus::Json;

namespace {

constexpr double kRainMm = 0.5;		//1 時間にこれだけ降れば、番号に関わらず雨

Json parse_column(const Json& text) {
	return js::truthy(text) ? Json::parse(text.as_string()) : Json::object({ { "time", Json::array() } });
}

//values[at]。無ければ null
const Json& value_at(const Json& values, std::size_t at) {
	static const Json kNone;
	return at < values.items().size() ? values.items()[at] : kNone;
}

bool is_rain(double precipitation, double code) {
	return precipitation >= kRainMm || (code >= 51 && code < 71);
}

//"雨: 12:00〜15:00, 18:00"
std::string rain_hours(const Json& hourly, const std::string& date) {
	std::string out;
	std::string start;
	std::string end;
	const auto close_range = [&] {
		if (start.empty() || end.empty()) return;
		out += (out.empty() ? "雨: " : ", ") + start + (start == end ? "" : "〜" + end);
		start.clear();
		end.clear();
	};
	const Json::Array& times = hourly.at("time").items();
	for (std::size_t at = 0; at < times.size(); ++at) {
		const std::string& time = times[at].as_string();
		if (!time.starts_with(date)) continue;
		if (is_rain(value_at(hourly.at("precipitation"), at).as_number(), value_at(hourly.at("weather_code"), at).as_number())) {
			end = written_clock(time);
			if (start.empty()) start = end;
		} else close_range();
	}
	close_range();
	return out;
}

}

std::string weather_section(db::Database& db, const std::string& date) {
	const Json row = db::select_one(db, "SELECT hourly_json, daily_json FROM weather_snapshots WHERE date = ? ORDER BY fetched_at DESC LIMIT 1", { date });
	if (row.is_null()) return "";
	const Json hourly = parse_column(row.at("hourly_json"));
	const Json daily = parse_column(row.at("daily_json"));
	if (!daily.at("time").is_array()) throw std::runtime_error("weather: the forecast has no days");
	const Json::Array& days = daily.at("time").items();
	const auto found = std::ranges::find(days, Json(date));
	if (found == days.end()) return "";
	const auto at = static_cast<std::size_t>(found - days.begin());

	const weather::Description sky = weather::describe_code(value_at(daily.at("weather_code"), at).as_number());
	std::string out = "## 天気\n" + sky.icon + " " + sky.label;
	const Json& highest = value_at(daily.at("temperature_max"), at);
	const Json& lowest = value_at(daily.at("temperature_min"), at);
	const auto degrees = [](const Json& value) { return js::to_string(lapilli::js_math::js_round(value.as_number())) + "℃"; };
	if (highest.is_number() && lowest.is_number()) out += " / 最高 " + degrees(highest) + " / 最低 " + degrees(lowest);
	const double rain_mm = value_at(daily.at("precipitation_sum"), at).as_number();
	if (rain_mm > 0) out += " / 降水 " + lapilli::js_math::js_to_fixed(rain_mm, 1) + "mm";
	const std::string hours = rain_hours(hourly, date);
	return hours.empty() ? out : out + "\n" + hours;
}

}
