// Domain: transit-rides
#include "transit/ride_detection.hpp"

#include <cmath>
#include <vector>

#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "transit/nearest_station.hpp"
#include "transit/ride_windows.hpp"

namespace memoria::server::transit {

using portus::Json;

namespace {

constexpr double kMinuteMs = 60'000;
constexpr double kHourMs = 60 * kMinuteMs;

std::vector<TrackPoint> track_since(db::Database& db, const std::string& since) {
	std::vector<TrackPoint> points;
	//空の since は「全部」。どの時刻の文字列も空より後ろなので、条件を分けなくてよい
	db.prepare("SELECT id, recorded_at, lat, lon, velocity_kmh FROM gps_locations WHERE user_id = 'me' AND recorded_at >= ? ORDER BY recorded_at ASC")
		.bind_all(since).for_each([&](const auto& row) {
			points.push_back({ row.column_int64(0), row.column_text(1), { row.column_double(2), row.column_double(3) }, row.column_double(4) });
		});
	return points;
}

//速さからの、乗り物の大まかな見当
const char* vehicle_by_speed(double max_kmh) {
	if (max_kmh >= 120) return "新幹線級";
	if (max_kmh >= 70) return "電車";
	if (max_kmh >= 40) return "電車/車";
	return "バス/車";
}

std::string line_between(const NearbyStation& from, const NearbyStation& to, double max_kmh) {
	if (from.line.empty() || to.line.empty()) return vehicle_by_speed(max_kmh);
	return from.line == to.line ? from.line : from.line + " → " + to.line;
}

bool is_recorded(db::Database& db, std::int64_t gps_end_id) {
	return db.prepare("SELECT 1 FROM transit_rides WHERE gps_end_id = ? LIMIT 1").bind_all(gps_end_id).first([](const auto&) { return true; }).value_or(false);
}

void add_ride(db::Database& db, const RideWindow& window, const NearbyStation& from, const NearbyStation& to) {
	const std::string notes = "🛰 GPS 自動検出 (max " + js::to_string(std::round(window.max_speed_kmh)) + " km/h, " + js::to_string(from.distance_m) + "m + " + js::to_string(to.distance_m) + "m 駅近傍)";
	db.prepare(R"sql(
		INSERT INTO transit_rides
		  (from_station, to_station, line_name, departure_at, arrival_at, duration_min,
		   from_lat, from_lon, arrival_lat, arrival_lon, transfer_count, notes,
		   detected_from_gps, gps_start_id, gps_end_id, max_speed_kmh)
		VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 0, ?, 1, ?, ?, ?))sql")
		.bind_all(from.name, to.name, line_between(from, to, window.max_speed_kmh), window.departed_at, window.to.recorded_at, std::round(window.duration_ms / kMinuteMs),
			window.from.at.latitude, window.from.at.longitude, window.to.at.latitude, window.to.at.longitude, notes,
			window.from.id, window.to.id, window.max_speed_kmh)
		.run();
}

}

Json to_json(const DetectionResult& result) {
	return Json::object({
		{ "scanned", result.scanned }, { "windows", result.windows }, { "inserted", result.inserted },
		{ "station_resolved", result.station_resolved }, { "skipped_dup", result.skipped_dup },
	});
}

DetectionResult detect_rides(db::SharedDatabase& database, const std::string& since) {
	const std::vector<TrackPoint> points = database.with([&](db::Database& db) { return track_since(db, since); });
	const std::vector<RideWindow> windows = find_ride_windows(points);
	DetectionResult result{ .scanned = static_cast<double>(points.size()), .windows = static_cast<double>(windows.size()) };
	for (const RideWindow& window : windows) {
		database.with([&](db::Database& db) {
			if (is_recorded(db, window.to.id)) {
				++result.skipped_dup;
				return;
			}
			const std::optional<NearbyStation> from = nearest_station(db, window.from.at);
			const std::optional<NearbyStation> to = nearest_station(db, window.to.at);
			if (!from || !to || from->name.empty() || to->name.empty()) return;
			result.station_resolved += 2;
			add_ride(db, window, *from, *to);
			++result.inserted;
		});
	}
	return result;
}

std::string hours_ago(double hours) {
	return js::iso_string(static_cast<double>(portus::now_ms()) - hours * kHourMs);
}

}
