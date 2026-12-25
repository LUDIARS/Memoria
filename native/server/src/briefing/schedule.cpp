// Domain: daily-briefing
#include "briefing/schedule.hpp"

#include <chrono>
#include <string>
#include <utility>

#include <portus/util.hpp>

#include "js/local_time.hpp"
#include "settings/store.hpp"

namespace memoria::server::briefing {

namespace {

constexpr double kMsPerMinute = 60'000;

const char* word(bool value) {
	return value ? "true" : "false";
}

}

Schedule::Schedule(Materials materials, DiscordOutlet discord, chains::Ledger& chains, portus::Logger log)
	: materials_(std::move(materials)), discord_(std::move(discord)), chains_(chains), log_(std::move(log)), task_("briefing", [this] { run_at(portus::now_ms()); }, log_) {}

void Schedule::start() {
	task_.schedule({ .first_delay = std::chrono::seconds(50), .interval = std::chrono::minutes(1) });
}

void Schedule::run_at(std::int64_t now_ms) {
	const Settings settings = briefing_settings(materials_.database.with(settings::load));
	const int hour = js::local_time(now_ms).hour;
	if (!settings.is_enabled || hour < settings.first_hour || hour >= settings.end_hour) return;
	const Outlets outlets = available_outlets(settings, discord_);
	if (!outlets.any()) return;		//送る先が無いのに、外へ聞かない
	if (static_cast<double>(now_ms - last_run_ms_) < settings.interval_minutes * kMsPerMinute) return;
	last_run_ms_ = now_ms;

	if (!settings.has_any_section()) return;
	const portus::Json sent = chains_.run_here(kSendLane, kOnlyTarget, [&](chains::Step& step) { return compose_and_deliver(materials_, settings, discord_, step); });
	log_.info("[briefing] posted " + sent.at("sections").dump() + " sections (discord=" + word(outlets.discord) + " hora=" + word(outlets.hora) + ")");
}

}
