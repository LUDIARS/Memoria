// Domain: plugin-packages
#include "user_apps/trends.hpp"

#include <vector>

#include <portus/util.hpp>

#include "db/json_row.hpp"
#include "http/request.hpp"

namespace memoria::server::user_apps {

using portus::Json;

void record_trend(db::Database& db, const std::string& app_id, const std::string& series, double value) {
	db::execute(db, "INSERT INTO plugin_trends (plugin_id, series, value, unit, at) VALUES (?, ?, ?, NULL, ?)", { app_id, series, value, portus::iso_time(portus::now_ms()) });
}

Json list_trends(db::Database& db, const TrendQuery& query) {
	constexpr double kMaxPoints = 5000;
	std::string sql = "SELECT plugin_id, series, value, unit, at FROM plugin_trends WHERE plugin_id = ?";
	std::vector<Json> values = { query.app_id };
	if (query.series) {
		sql += " AND series = ?";
		values.emplace_back(*query.series);
	}
	if (query.since) {
		sql += " AND at >= ?";
		values.emplace_back(*query.since);
	}
	values.emplace_back(http::js_min(http::js_max(query.limit, 1), kMaxPoints));
	return db::select_all(db, (sql + " ORDER BY at ASC LIMIT ?").c_str(), values);
}

Json list_series(db::Database& db, const std::string& app_id) {
	Json series = Json::array();
	const Json rows = db::select_all(db, "SELECT DISTINCT series FROM plugin_trends WHERE plugin_id = ? ORDER BY series", { app_id });
	for (const Json& row : rows.items()) series.push_back(row.at("series"));
	return series;
}

}
