// Domain: activity-tracking
#include "activity/app_samples.hpp"

#include <cmath>

#include "db/json_row.hpp"

namespace memoria::server::activity {

using portus::Json;

void add_app_sample(db::Database& db, const ForegroundApp& app, double interval_sec) {
	db::execute(db, "INSERT INTO app_samples (sampled_at, process_name, window_title, sample_interval_sec) VALUES (datetime('now'), ?, ?, ?)",
		{ app.process_name, app.window_title ? Json(*app.window_title) : Json(), interval_sec });
}

Json recent_app_samples(db::Database& db, double limit) {
	return db::select_all(db, "SELECT id, sampled_at, process_name, window_title FROM app_samples ORDER BY sampled_at DESC LIMIT ?", { limit });
}

Json app_totals_on(db::Database& db, const std::string& date) {
	return db::select_all(db, R"sql(
		SELECT process_name, SUM(sample_interval_sec) AS total_sec, COUNT(*) AS samples, MAX(sampled_at) AS last_at
		FROM app_samples
		WHERE date(sampled_at, 'localtime') = ?
		GROUP BY process_name
		ORDER BY total_sec DESC
		LIMIT 50)sql", { date });
}

Json work_time_on(db::Database& db, const std::string& date) {
	const Json work = db::select_one(db, R"sql(
		SELECT COALESCE(SUM(s.sample_interval_sec), 0) AS total_sec, COUNT(*) AS samples
		FROM app_samples s
		JOIN applications a ON a.process_name = s.process_name
		WHERE date(s.sampled_at, 'localtime') = ? AND a.kind = 'work' AND a.status = 'done')sql", { date });
	const Json by_kind = db::select_all(db, R"sql(
		SELECT a.kind, COALESCE(SUM(s.sample_interval_sec), 0) AS total_sec, COUNT(*) AS samples
		FROM app_samples s
		JOIN applications a ON a.process_name = s.process_name
		WHERE date(s.sampled_at, 'localtime') = ? AND a.status = 'done'
		GROUP BY a.kind)sql", { date });
	const double seconds = work.at("total_sec").as_number();
	return Json::object({
		{ "date", date }, { "work_total_sec", seconds }, { "work_total_min", std::floor(seconds / 60 + 0.5) }, { "work_samples", work.at("samples") }, { "by_kind", by_kind },
	});
}

}
