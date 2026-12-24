// Domain: home-presence-notice
#include "home_presence/watcher.hpp"

#include <chrono>
#include <string>
#include <utility>

#include <portus/util.hpp>

#include "home_presence/place.hpp"

namespace memoria::server::home_presence {

namespace {

constexpr double kMsPerMinute = 60'000;
constexpr double kEarthRadiusM = 6'371'000;		//Node 版がこの判定だけで使っている半径

}

std::optional<Event> evaluate(db::Database& db, std::int64_t now_ms) {
	const settings::Values values = settings::load(db);
	const Config config = load_config(values);
	if (!config.is_enabled) return std::nullopt;
	const std::optional<Home> home = find_home(db, values);
	if (!home) return std::nullopt;
	const std::optional<Fix> fix = latest_fix(db);
	if (!fix || static_cast<double>(now_ms - fix->recorded_at) > config.stale_minutes * kMsPerMinute) return std::nullopt;

	const std::optional<State> previous = load_state(values);
	const Zone zone = classify(geo::meters_between(home->at, fix->at, kEarthRadiusM), previous ? std::optional(previous->zone) : std::nullopt,
		{ .home_m = home->radius_m, .near_m = config.near_radius_m, .margin_m = config.margin_m });
	const Detection detection = detect(previous, zone, now_ms, config.cooldown_minutes * kMsPerMinute);
	settings::save(db, { { kStateKey, to_json(detection.next).dump() } });
	return detection.event;
}

Watcher::Watcher(NoticeDeps deps) : deps_(std::move(deps)), task_("home presence", [this] { run_at(portus::now_ms()); }, deps_.log) {}

void Watcher::start() {
	task_.schedule({ .first_delay = std::chrono::seconds(20), .interval = std::chrono::minutes(1) });
}

void Watcher::run_at(std::int64_t now_ms) {
	const std::optional<Event> event = deps_.database.with([&](db::Database& db) { return evaluate(db, now_ms); });
	if (!event) return;
	deps_.log.info(std::string("[home-presence] event=") + name_of(*event));
	announce(deps_, *event, now_ms);
}

}
