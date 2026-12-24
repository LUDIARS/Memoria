// Domain: environment-sensing
#include "weather/snapshots.hpp"

#include <cmath>
#include <limits>

#include <portus/util.hpp>

#include "db/json_row.hpp"
#include "js/coerce.hpp"

namespace memoria::server::weather {

using portus::Json;

namespace {

Json empty_series(std::initializer_list<const char*> names) {
	Json out = Json::object();
	for (const char* name : names) out.set(name, Json::array());
	return out;
}

Json parsed_or(const Json& text, const Json& fallback) {
	return js::truthy(text) ? Json::parse(text.as_string()) : fallback;
}

std::optional<Snapshot> snapshot_of(const Json& row) {
	if (row.is_null()) return std::nullopt;
	return Snapshot{
		.date = row.at("date").as_string(), .fetched_at = row.at("fetched_at").as_number(),
		.forecast = {
			.at = { row.at("lat").as_number(), row.at("lon").as_number() },
			.timezone = "auto",
			.current = parsed_or(row.at("current_json"), Json()),
			.hourly = parsed_or(row.at("hourly_json"), empty_series({ "time", "temperature", "precipitation", "precipitation_probability", "weather_code" })),
			.daily = parsed_or(row.at("daily_json"), empty_series({ "time", "weather_code", "temperature_max", "temperature_min", "precipitation_sum", "sunrise", "sunset" })),
		},
	};
}

}

void insert_snapshot(db::Database& db, const std::string& date, const Forecast& forecast) {
	db::execute(db, "INSERT INTO weather_snapshots (fetched_at, date, lat, lon, current_json, hourly_json, daily_json) VALUES (?, ?, ?, ?, ?, ?, ?)", {
		portus::now_ms(), date, forecast.at.latitude, forecast.at.longitude,
		forecast.current.is_null() ? Json() : Json(forecast.current.dump()), forecast.hourly.dump(), forecast.daily.dump(),
	});
}

std::optional<Snapshot> latest_snapshot(db::Database& db) {
	return snapshot_of(db::select_one(db, "SELECT * FROM weather_snapshots ORDER BY fetched_at DESC LIMIT 1"));
}

std::optional<Snapshot> latest_snapshot_of(db::Database& db, const std::string& date) {
	return snapshot_of(db::select_one(db, "SELECT * FROM weather_snapshots WHERE date = ? ORDER BY fetched_at DESC LIMIT 1", { date }));
}

std::optional<geo::Point> fixed_location(const settings::Values& values) {
	constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
	const geo::Point at{ values.number("weather.fixed_lat", kNaN), values.number("weather.fixed_lon", kNaN) };
	if (!std::isfinite(at.latitude) || !std::isfinite(at.longitude) || (at.latitude == 0 && at.longitude == 0)) return std::nullopt;
	return at;
}

std::optional<geo::Point> latest_gps(db::Database& db) {
	const Json row = db::select_one(db, "SELECT lat, lon FROM gps_locations ORDER BY recorded_at DESC LIMIT 1");
	if (row.is_null()) return std::nullopt;
	return geo::Point{ row.at("lat").as_number(), row.at("lon").as_number() };
}

}
