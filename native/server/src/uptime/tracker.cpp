// Domain: service-runtime
#include "uptime/tracker.hpp"

#include <cstddef>
#include <cstdint>
#include <exception>
#include <optional>
#include <utility>

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

#include <lapilli/fs.hpp>
#include <memoria/shared/file_text.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "db/json_row.hpp"
#include "db/parsed_column.hpp"

namespace memoria::server::uptime {

using portus::Json;

namespace {

constexpr std::chrono::milliseconds kBeatEvery{ 1000 };
constexpr std::size_t kMaxHeartbeatBytes = 64 * 1024;

int process_id() {
#ifdef _WIN32
	return _getpid();
#else
	return static_cast<int>(getpid());
#endif
}

void insert_event(db::Database& db, const char* type, const std::string& occurred_at, const Json& ended_at, const Json& duration_ms, const Json& details) {
	db::execute(db, "INSERT INTO server_events (type, occurred_at, ended_at, duration_ms, details_json) VALUES (?, ?, ?, ?, ?)",
		{ type, occurred_at, ended_at, duration_ms, details.dump() });
}

}

Tracker::Tracker(db::SharedDatabase& database, const std::filesystem::path& data_dir, portus::Logger log)
	: database_(database), file_(data_dir / "heartbeat.json"), log_(std::move(log)), started_at_(portus::iso_time(portus::now_ms())),
	  ticks_("[uptime] heartbeat", [this] { beat(); }, log_) {
	record_start(portus::parse_iso8601_ms(started_at_).value_or(0));
	ticks_.schedule({ .first_delay = std::chrono::milliseconds{ 0 }, .interval = kBeatEvery });
}

void Tracker::record_start(std::int64_t started_ms) {
	const std::optional<std::int64_t> last_beat = portus::parse_iso8601_ms(heartbeat().at("last_heartbeat_at").as_string());
	const std::int64_t gap_ms = last_beat ? started_ms - *last_beat : 0;
	const char* gap_type = gap_ms <= kDowntimeThresholdMs ? "restart" : "downtime";
	database_.with([&](db::Database& db) {
		insert_event(db, "start", started_at_, {}, {}, Json::object({ { "pid", process_id() } }));
		if (gap_ms > 0) insert_event(db, gap_type, portus::iso_time(*last_beat), started_at_, gap_ms, Json::object({ { "reason", "inferred from heartbeat gap" } }));
	});
	if (gap_ms > 0) log_.info("[uptime] previous run ended " + portus::iso_time(*last_beat) + " — " + gap_type + " " + std::to_string(gap_ms / 1000) + "s");
}

void Tracker::beat() {
	const std::lock_guard lock(file_mutex_);
	if (has_stopped_) return;
	const Json now = Json::object({ { "server_started_at", started_at_ }, { "last_heartbeat_at", portus::iso_time(portus::now_ms()) }, { "pid", process_id() } });
	lapilli::fs::write_file(file_, now.dump());
}

void Tracker::record_stop(std::string_view signal) {
	const std::string now = portus::iso_time(portus::now_ms());
	{
		const std::lock_guard lock(file_mutex_);
		if (has_stopped_) return;
		has_stopped_ = true;
	}
	ticks_.pause();
	//記録できなくても、終わるのは止めない
	try {
		database_.with([&](db::Database& db) {
			insert_event(db, "stop", now, {}, {}, Json::object({ { "signal", signal }, { "started_at", started_at_ } }));
		});
		const Json last = Json::object({ { "server_started_at", started_at_ }, { "last_heartbeat_at", now }, { "clean_shutdown", true }, { "signal", signal } });
		const std::lock_guard lock(file_mutex_);
		lapilli::fs::write_file(file_, last.dump());
	} catch (const std::exception& error) {
		log_.warn(std::string("[uptime] could not record the stop: ") + error.what());
	}
}

Json Tracker::heartbeat() const {
	const std::lock_guard lock(file_mutex_);
	const std::optional<std::string> text = shared::read_file(file_, kMaxHeartbeatBytes);
	return text ? db::parsed_or_null(Json(*text)) : Json();
}

}
