// Domain: memo-and-diary
#include "diary/weekly_reports.hpp"

#include "db/json_row.hpp"
#include "db/parsed_column.hpp"

namespace memoria::server::diary {

using portus::Json;

Json find_weekly(db::Database& db, const std::string& week_start) {
	Json row = db::select_one(db, "SELECT * FROM weekly_reports WHERE week_start = ?", { week_start });
	if (!row.is_null()) row.set("github_summary", db::parsed_or_null(row.at("github_summary_json")));
	return row;
}

Json list_weekly(db::Database& db, const std::string& month) {
	return db::select_all(db, R"sql(
		SELECT week_start, week_end, week_in_month, status, summary, updated_at
		FROM weekly_reports
		WHERE month = ?
		ORDER BY week_start ASC)sql", { month });
}

void save_weekly(db::Database& db, const Week& week, const WeeklyPatch& patch) {
	const auto or_null = [](const std::optional<std::string>& text) { return text ? Json(*text) : Json(); };
	db::execute(db, R"sql(
		INSERT INTO weekly_reports (week_start, week_end, month, week_in_month, summary, github_summary_json, status, error)
		VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8)
		ON CONFLICT(week_start) DO UPDATE SET
		  week_end = ?2, month = ?3, week_in_month = ?4,
		  summary = COALESCE(?5, summary),
		  github_summary_json = COALESCE(?6, github_summary_json),
		  status = ?7, error = ?8, updated_at = datetime('now'))sql",
		{ week.range.start, week.range.end, week.month, week.week_in_month, or_null(patch.summary), patch.github.is_null() ? Json() : Json(patch.github.dump()), patch.status, or_null(patch.error) });
}

void remove_weekly(db::Database& db, const std::string& week_start) {
	db::execute(db, "DELETE FROM weekly_reports WHERE week_start = ?", { week_start });
}

}
