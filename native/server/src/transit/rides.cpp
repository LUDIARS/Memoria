// Domain: transit-rides
#include "transit/rides.hpp"

#include <vector>

#include "db/json_row.hpp"
#include "db/local_time.hpp"
#include "js/coerce.hpp"

namespace memoria::server::transit {

using portus::Json;

namespace {

//乗り換えの区間。無い・読めないときは空の並び
Json segments_of(const Json& text) {
	if (text.as_string().empty()) return Json::array();
	try {
		return Json::parse(text.as_string());
	} catch (const portus::JsonError&) {
		return Json::array();
	}
}

Json describe(const Json& row) {
	Json out = Json::object();
	for (const char* key : { "id", "recorded_at", "from_station", "to_station", "line_name", "train_type", "departure_at", "arrival_at", "duration_min", "fare_yen",
			"from_lat", "from_lon", "arrival_lat", "arrival_lon", "transfer_count" }) {
		out.set(key, row.at(key));
	}
	out.set("segments", segments_of(row.at("segments_json")));
	out.set("notes", row.at("notes"));
	out.set("detected_from_gps", row.at("detected_from_gps").as_number() != 0);
	out.set("max_speed_kmh", row.at("max_speed_kmh"));
	return out;
}

Json describe_all(const Json& rows) {
	Json out = Json::array();
	for (const Json& row : rows.items()) out.push_back(describe(row));
	return out;
}

}

std::int64_t add_ride(db::Database& db, const Json& body) {
	const Json& transfers = body.at("transfer_count");
	const Json& segments = body.at("segments");
	std::vector<Json> values;
	for (const char* key : { "from_station", "to_station", "line_name", "train_type", "departure_at", "arrival_at", "duration_min", "fare_yen", "from_lat", "from_lon", "arrival_lat", "arrival_lon" }) {
		values.push_back(body.at(key));
	}
	values.push_back(transfers.is_null() ? Json(0) : transfers);
	values.push_back(js::truthy(segments) ? Json(segments.dump()) : Json());
	values.push_back(body.at("notes"));
	return db::execute(db, R"sql(
		INSERT INTO transit_rides
		  (from_station, to_station, line_name, train_type,
		   departure_at, arrival_at, duration_min, fare_yen,
		   from_lat, from_lon, arrival_lat, arrival_lon,
		   transfer_count, segments_json, notes)
		VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?))sql", values).last_insert_rowid;
}

Json rides_of_date(db::Database& db, const std::string& date) {
	const std::string time = db::local_time_of_ride();
	return describe_all(db::select_all(db, ("SELECT * FROM transit_rides WHERE date(" + time + ") = ? ORDER BY " + time + " ASC").c_str(), { date }));
}

Json recent_rides(db::Database& db, double limit) {
	return describe_all(db::select_all(db, "SELECT * FROM transit_rides ORDER BY recorded_at DESC LIMIT ?", { limit }));
}

std::int64_t remove_ride(db::Database& db, double id) {
	return db::execute(db, "DELETE FROM transit_rides WHERE id = ?", { id }).changes;
}

}
