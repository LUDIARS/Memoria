// Domain: environment-sensing
#include "weather/settings.hpp"

#include <algorithm>
#include <cmath>

#include <lapilli/js_math.hpp>
#include <portus/text.hpp>

namespace memoria::server::weather {

namespace {

constexpr double kDefaultThreshold = 0.5;
constexpr double kDefaultHour = 7;
constexpr double kLastHour = 23;

std::string trimmed(const std::string& text) {
	return std::string(portus::ecma_trim(text));
}

double finite_number(const settings::Values& values, std::string_view key, double fallback) {
	const double value = values.number(key, fallback);
	return std::isfinite(value) ? value : fallback;
}

//"a, b" のうち知っている相手。1 つも無ければ、鍵の要らない相手の全部
std::vector<std::string> chosen_sources(const std::string& listed) {
	std::vector<std::string> ids;
	std::size_t start = 0;
	while (start <= listed.size()) {
		const std::size_t end = std::min(listed.find(',', start), listed.size());
		std::string id = trimmed(listed.substr(start, end - start));
		if (is_known_source(id)) ids.push_back(std::move(id));
		start = end + 1;
	}
	return ids.empty() ? default_source_ids() : ids;
}

}

WeatherSettings weather_settings(const settings::Values& values) {
	const std::string contact = trimmed(values.find("weather.contact_email").value_or("noreply@memoria.local"));
	return {
		.source_ids = chosen_sources(values.text("weather.sources.enabled")),
		.keys = {
			.openweathermap = trimmed(values.text("weather.sources.openweathermap.api_key")),
			.weatherapi = trimmed(values.text("weather.sources.weatherapi.api_key")),
			.user_agent = "Memoria/1.0 (+https://github.com/LUDIARS; " + contact + ")",
		},
		.agreement_threshold = std::clamp(finite_number(values, "weather.agreement_threshold", kDefaultThreshold), 0.0, 1.0),
		.briefing = {
			.is_enabled = values.find("weather.morning_briefing.enabled").value_or("true") != "false",
			.hour = static_cast<int>(std::clamp(lapilli::js_math::js_round(finite_number(values, "weather.morning_briefing.hour", kDefaultHour)), 0.0, kLastHour)),
			.notify_when_clear = values.text("weather.morning_briefing.notify_when_clear") == "true",
		},
	};
}

}
