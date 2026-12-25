// Domain: location-and-presence
#include "locations/store.hpp"

#include <utility>
#include <vector>

#include "db/json_row.hpp"
#include "db/local_time.hpp"

namespace memoria::server::locations {

using portus::Json;

namespace {

struct RecentFix {
	std::int64_t id = 0;
	geo::Point at;
	std::string recorded_at;
	std::string samples_first_at;
};

//新しい順に 2 つまで
std::vector<RecentFix> last_two(db::Database& db, const Fix& fix) {
	std::vector<RecentFix> out;
	db.prepare(R"sql(
		SELECT id, lat, lon, recorded_at, samples_count, samples_first_at
		FROM gps_locations
		WHERE user_id = ? AND IFNULL(device_id, '') = IFNULL(?, '')
		ORDER BY recorded_at DESC
		LIMIT 2)sql")
		.bind_all(fix.user_id, fix.device_id).for_each([&](const auto& row) {
			out.push_back({ row.column_int64(0), { row.column_double(1), row.column_double(2) }, row.column_text(3), row.column_is_null(5) ? "" : row.column_text(5) });
		});
	return out;
}

//last にまとめた点の、どれよりも前か。あとから届いた古い点で、last の時刻を戻さないため
bool is_before(const Fix& fix, const RecentFix& last) {
	return fix.recorded_at < (last.samples_first_at.empty() ? last.recorded_at : last.samples_first_at);
}

bool is_stationary(const geo::Point& anchor, const geo::Point& last, const geo::Point& now) {
	return geo::meters_between(anchor, last) < kStationaryM && geo::meters_between(anchor, now) < kStationaryM && geo::meters_between(last, now) < kStationaryM;
}

}

Stored insert(db::Database& db, const Fix& fix) {
	lapilli::sqlite::Transaction tx(db);
	const std::optional<std::int64_t> same = db.prepare(R"sql(
		SELECT id FROM gps_locations
		WHERE user_id = ? AND IFNULL(device_id, '') = IFNULL(?, '') AND recorded_at = ?
		LIMIT 1)sql")
		.bind_all(fix.user_id, fix.device_id, fix.recorded_at).first([](const auto& row) { return row.column_int64(0); });
	if (same) return { Outcome::duplicate, *same };

	const std::vector<RecentFix> recent = last_two(db, fix);
	if (recent.size() == 2 && is_stationary(recent[1].at, recent[0].at, fix.at) && !is_before(fix, recent[0])) {
		const RecentFix& last = recent[0];
		const std::string& first_at = last.samples_first_at.empty() ? last.recorded_at : last.samples_first_at;
		//まとめた行の時刻は、終わりの点のもの。その間に入る点は、もう数えた点の送り直し
		if (fix.recorded_at >= first_at && fix.recorded_at < last.recorded_at) return { Outcome::duplicate, last.id };
		db.prepare(R"sql(
			UPDATE gps_locations
			SET recorded_at = ?, lat = ?, lon = ?,
			    accuracy_m = ?, altitude_m = ?, velocity_kmh = ?, course_deg = ?,
			    battery_pct = ?, conn = ?, raw_json = ?,
			    samples_count = samples_count + 1,
			    samples_first_at = COALESCE(samples_first_at, ?)
			WHERE id = ?)sql")
			.bind_all(fix.recorded_at, fix.at.latitude, fix.at.longitude, fix.accuracy_m, fix.altitude_m, fix.velocity_kmh, fix.course_deg,
				fix.battery_pct, fix.conn, fix.raw_json, first_at, last.id)
			.run();
		tx.commit();
		return { Outcome::merged, last.id };
	}

	const auto result = db.prepare(R"sql(
		INSERT INTO gps_locations
		  (user_id, device_id, recorded_at, lat, lon,
		   accuracy_m, altitude_m, velocity_kmh, course_deg, battery_pct, conn, raw_json,
		   samples_count, samples_first_at)
		VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 1, NULL))sql")
		.bind_all(fix.user_id, fix.device_id, fix.recorded_at, fix.at.latitude, fix.at.longitude, fix.accuracy_m, fix.altitude_m, fix.velocity_kmh,
			fix.course_deg, fix.battery_pct, fix.conn, fix.raw_json)
		.run();
	tx.commit();
	return { Outcome::inserted, result.last_insert_rowid };
}

Json list_range(db::Database& db, const Range& range) {
	std::string where = "user_id = 'me'";
	std::vector<Json> values;
	const auto add = [&](const std::optional<std::string>& value, const char* condition) {
		if (!value || value->empty()) return;
		where += condition;
		values.emplace_back(*value);
	};
	add(range.from, " AND recorded_at >= ?");
	add(range.to, " AND recorded_at <= ?");
	add(range.device_id, " AND device_id = ?");
	const std::string sql = R"sql(
		SELECT id, user_id, device_id, recorded_at, lat, lon,
		       accuracy_m, altitude_m, velocity_kmh, course_deg, battery_pct, conn,
		       samples_count, samples_first_at
		FROM gps_locations
		WHERE )sql" + where + " ORDER BY recorded_at ASC";
	return db::select_all(db, sql.c_str(), values);
}

Json list_for_date(db::Database& db, const std::string& date) {
	return db::select_all(db, R"sql(
		SELECT id, device_id, recorded_at, lat, lon,
		       accuracy_m, altitude_m, velocity_kmh, course_deg,
		       samples_count, samples_first_at,
		       place_name, place_address, place_source
		FROM gps_locations
		WHERE user_id = 'me' AND date(recorded_at, 'localtime') = ?
		ORDER BY recorded_at ASC)sql", { date });
}

Json transit_rides_for_date(db::Database& db, const std::string& date) {
	const std::string time = db::local_time_of_ride();
	return db::select_all(db, (R"sql(
		SELECT id, from_station, to_station, line_name, train_type,
		       departure_at, arrival_at, duration_min, fare_yen,
		       from_lat, from_lon, arrival_lat, arrival_lon
		FROM transit_rides
		WHERE date()sql" + time + ") = ? ORDER BY " + time + " ASC").c_str(), { date });
}

Json list_days(db::Database& db, double limit) {
	return db::select_all(db, R"sql(
		SELECT date(recorded_at, 'localtime') AS day,
		       COUNT(*)                       AS points,
		       MIN(recorded_at)               AS first_at,
		       MAX(recorded_at)               AS last_at
		FROM gps_locations
		WHERE user_id = 'me'
		GROUP BY day
		ORDER BY day DESC
		LIMIT ?)sql", { limit });
}

Json latest(db::Database& db) {
	return db::select_one(db, R"sql(
		SELECT id, user_id, device_id, recorded_at, lat, lon,
		       accuracy_m, altitude_m, velocity_kmh, course_deg,
		       place_name, place_address, place_source
		FROM gps_locations ORDER BY recorded_at DESC LIMIT 1)sql");
}

Json newest(db::Database& db, const std::optional<std::string>& device_id, double limit) {
	std::vector<Json> values;
	if (device_id) values.emplace_back(*device_id);
	values.emplace_back(limit);
	const std::string sql = std::string(R"sql(
		SELECT id, user_id, device_id, recorded_at, lat, lon,
		       accuracy_m, altitude_m, velocity_kmh, course_deg, raw_json,
		       place_name, place_address, place_source
		FROM gps_locations)sql") + (device_id ? " WHERE device_id = ?" : "") + " ORDER BY id DESC LIMIT ?";
	return db::select_all(db, sql.c_str(), values);
}

std::int64_t remove_older_than(db::Database& db, const std::string& older_than) {
	return db::execute(db, "DELETE FROM gps_locations WHERE user_id = 'me' AND recorded_at < ?", { older_than }).changes;
}

std::int64_t forget_failed_places(db::Database& db) {
	return db::execute(db, "UPDATE gps_locations SET place_resolved_at = NULL, place_source = NULL WHERE place_source = 'failed'").changes;
}

}
