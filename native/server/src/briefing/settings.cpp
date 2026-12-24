// Domain: daily-briefing
#include "briefing/settings.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string_view>

#include <lapilli/js_math.hpp>
#include <portus/text.hpp>

#include "weather/snapshots.hpp"

namespace memoria::server::briefing {

namespace {

constexpr const char* kDefaultHoraUrl = "http://127.0.0.1:5179/api/say";
constexpr double kMinMinutes = 5;

//数でなければ fallback
double rounded(const settings::Values& values, std::string_view key, double fallback) {
	const double value = values.number(key, std::numeric_limits<double>::quiet_NaN());
	return lapilli::js_math::js_round(std::isfinite(value) ? value : fallback);
}

std::vector<std::string> split_names(std::string_view names) {
	std::vector<std::string> out;
	for (std::size_t start = 0; start <= names.size();) {
		const std::size_t end = std::min(names.find(',', start), names.size());
		if (const std::string_view name = portus::ecma_trim(names.substr(start, end - start)); !name.empty()) out.emplace_back(name);
		start = end + 1;
	}
	return out;
}

}

Settings briefing_settings(const settings::Values& values) {
	const double interval = std::max(kMinMinutes, rounded(values, "briefing.interval_minutes", 30));
	return {
		.is_enabled = values.flag("briefing.enabled", true),
		.interval_minutes = interval,
		.first_hour = std::clamp(rounded(values, "briefing.active_start_hour", 6), 0.0, 23.0),
		.end_hour = std::clamp(rounded(values, "briefing.active_end_hour", 23), 1.0, 24.0),
		.sends_to_discord = values.flag("briefing.discord", true),
		.sends_to_hora = values.flag("briefing.hora.enabled", false),
		.hora_url = std::string(portus::ecma_trim(values.find("briefing.hora.url").value_or(kDefaultHoraUrl))),
		.has_trains = values.flag("briefing.section.train", true),
		.has_weather = values.flag("briefing.section.weather", true),
		.has_environment = values.flag("briefing.section.environment", true),
		.has_news = values.flag("briefing.section.news", true),
		.has_tasks = values.flag("briefing.section.tasks", true),
		.has_disasters = values.flag("briefing.section.disaster", true),
		.train_lines = split_names(values.text("briefing.train.lines")),
		.news_minutes = std::max(kMinMinutes, rounded(values, "briefing.news_window_minutes", interval)),
		.warning_area = std::string(portus::ecma_trim(values.text("briefing.disaster.jma_area_code"))),
		.min_quake_scale = rounded(values, "briefing.disaster.eq_min_scale", 30),
		.fixed_location = weather::fixed_location(values),
	};
}

}
