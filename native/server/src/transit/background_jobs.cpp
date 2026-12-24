// Domain: transit-rides
#include "transit/background_jobs.hpp"

#include <chrono>
#include <utility>

#include "settings/privacy.hpp"
#include "settings/store.hpp"
#include "transit/ride_detection.hpp"
#include "transit/station_import.hpp"

namespace memoria::server::transit {

namespace {

using namespace std::chrono_literals;

constexpr auto kImportDelay = 10s;
constexpr auto kDetectionDelay = 30s;
constexpr auto kDetectionInterval = 1h;
constexpr double kDetectionHours = 26;		//前の日の終わりに乗った分も、次の日のうちに拾う

void detect_recent(db::SharedDatabase& database, const portus::Logger& log) {
	if (!settings::feature_enabled(database.with(settings::load), "tracks_enabled")) return;
	const DetectionResult result = detect_rides(database, hours_ago(kDetectionHours));
	if (result.inserted > 0) log.info("[transit-detect] " + to_json(result).dump());
}

}

BackgroundJobs::BackgroundJobs(db::SharedDatabase& database, EnvLookup env, runtime::StopFlag stop, portus::Logger log)
	: station_import_("[stations] import", [deps = StationImportDeps{ database, std::move(env), std::move(stop), log }] { import_stations_if_empty(deps); }, log),
	  detection_("[transit-detect]", [&database, log] { detect_recent(database, log); }, log) {}

void BackgroundJobs::start() {
	station_import_.schedule({ .first_delay = kImportDelay });
	detection_.schedule({ .first_delay = kDetectionDelay, .interval = kDetectionInterval });
}

void BackgroundJobs::stop() {
	station_import_.stop();
	detection_.stop();
}

}
