// Domain: environment-sensing
#include "weather/rain_alert.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <stdexcept>
#include <utility>

#include <lapilli/js_math.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"
#include "settings/privacy.hpp"
#include "settings/store.hpp"
#include "weather/codes.hpp"
#include "weather/snapshots.hpp"

namespace memoria::server::weather {

using portus::Json;

namespace {

constexpr int kFirstHour = 5;
constexpr int kEndHour = 22;
constexpr int kLookAheadHours = 6;
constexpr const char* kLastSent = "weather.rain_alert.last_sent_date";

push::Notice notice_of(const std::string& today, std::string title, std::string body) {
	return { std::move(title), std::move(body), "memoria-weather-rain-" + today, "/?tab=weather" };
}

std::string two_digits(int number) {
	return (number < 10 ? "0" : "") + std::to_string(number);
}

const Json* element(const Json& values, std::size_t at) {
	return at < values.items().size() ? &values.items()[at] : nullptr;
}

//今日の分がまだで、機能が入っていれば、予報を聞く場所
std::optional<geo::Point> place_to_watch(db::Database& db, const std::string& today) {
	const settings::Values values = settings::load(db);
	if (!settings::feature_enabled(values, "weather_enabled") || !settings::feature_enabled(values, "weather_rain_alert_enabled")) return std::nullopt;
	if (values.find(kLastSent) == today) return std::nullopt;
	const std::optional<geo::Point> fixed = fixed_location(values);
	return fixed ? fixed : latest_gps(db);
}

}

std::optional<push::Notice> rain_notice(const Forecast& forecast, const std::string& today, std::int64_t now_ms) {
	if (is_raining_now(forecast)) {
		const Description sky = describe_code(forecast.current.find("weather_code"));
		const Json& amount = forecast.current.at("precipitation");
		if (!amount.is_number()) throw std::runtime_error("the forecast has no precipitation");
		return notice_of(today, sky.icon + " 雨が降っています", sky.label + " (降水 " + lapilli::js_math::js_to_fixed(amount.as_number(), 1) + "mm) — 外出時は傘を");
	}
	const std::optional<std::string> next = next_rain_start(forecast, today, now_ms, kLookAheadHours);
	if (!next) return std::nullopt;
	const Json::Array& times = forecast.hourly.at("time").items();
	const auto at = static_cast<std::size_t>(std::ranges::find(times, Json(*next)) - times.begin());
	const Description sky = describe_code(element(forecast.hourly.at("weather_code"), at));
	const Json* chance = element(forecast.hourly.at("precipitation_probability"), at);
	const js::LocalTime starts_at = js::local_time(js::parse_date(*next).value_or(now_ms));
	return notice_of(today, sky.icon + " " + two_digits(starts_at.hour) + ":" + two_digits(starts_at.minute) + " 頃から" + sky.label,
		"今日この後" + sky.label + "の予報" + (chance && !chance->is_null() ? " (降水確率 " + js::to_string(*chance) + "%)" : "") + " — 出発前に傘の用意を");
}

bool is_active_hour(std::int64_t now_ms) {
	const int hour = js::local_time(now_ms).hour;
	return hour >= kFirstHour && hour < kEndHour;
}

RainAlert::RainAlert(WeatherDeps deps, push::Notify notify, portus::Logger log)
	: deps_(std::move(deps)), notify_(std::move(notify)), log_(std::move(log)), task_("weather alert", [this] { run(); }, log_) {}

void RainAlert::start() {
	task_.schedule({ .first_delay = std::chrono::seconds(15), .interval = std::chrono::minutes(30) });
}

void RainAlert::run() {
	const std::int64_t now = portus::now_ms();
	if (!is_active_hour(now)) return;
	const std::string today = js::local_date(now);
	const std::optional<geo::Point> at = deps_.database.with([&](db::Database& db) { return place_to_watch(db, today); });
	if (!at) return;
	const Forecast forecast = fetch_forecast(*at, deps_.env, deps_.stop);
	deps_.database.with([&](db::Database& db) { insert_snapshot(db, today, forecast); });
	const std::optional<push::Notice> notice = rain_notice(forecast, today, portus::now_ms());
	if (!notice) return;
	notify_(*notice);
	deps_.database.with([&](db::Database& db) { settings::save(db, { { kLastSent, today } }); });
	log_.info("[weather alert] sent for " + today + ": " + notice->title);
}

}
