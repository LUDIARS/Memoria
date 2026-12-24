// Domain: environment-sensing
#include "weather/morning_briefing.hpp"

#include <chrono>
#include <optional>
#include <string>
#include <utility>

#include <portus/util.hpp>

#include "js/local_time.hpp"
#include "settings/privacy.hpp"
#include "weather/briefing.hpp"
#include "weather/settings.hpp"

namespace memoria::server::weather {

namespace {

constexpr const char* kLastSent = "weather.morning_briefing.last_sent_date";

}

bool is_briefing_due(const settings::Values& values, std::int64_t now_ms) {
	if (!settings::feature_enabled(values, "weather_enabled")) return false;
	const BriefingSettings briefing = weather_settings(values).briefing;
	const js::LocalTime now = js::local_time(now_ms);
	return briefing.is_enabled && now.hour == briefing.hour && now.minute == 0 && values.find(kLastSent) != js::local_date(now_ms);
}

MorningBriefing::MorningBriefing(WeatherDeps deps, push::Notify notify, portus::Logger log)
	: deps_(std::move(deps)), notify_(std::move(notify)), log_(std::move(log)), task_("weather briefing", [this] { run(); }, log_) {}

void MorningBriefing::start() {
	task_.schedule({ .first_delay = std::chrono::seconds(20), .interval = std::chrono::minutes(1) });
}

void MorningBriefing::run() {
	const std::int64_t now = portus::now_ms();
	const settings::Values values = deps_.database.with(settings::load);
	if (!is_briefing_due(values, now)) return;
	const std::string today = js::local_date(now);
	const std::optional<BriefingMessage> message = briefing_message(build_briefing(deps_, now), weather_settings(values).briefing.notify_when_clear);
	//知らせることが無くても、今日の分は済んだことにする
	deps_.database.with([&](db::Database& db) { settings::save(db, { { kLastSent, today } }); });
	if (!message) {
		log_.info("[weather briefing] " + today + ": no rain, so nobody was notified");
		return;
	}
	notify_({ message->title, message->body, "memoria-weather-briefing-" + today, "/?tab=weather" });
	log_.info("[weather briefing] sent for " + today + ": " + message->title);
}

}
