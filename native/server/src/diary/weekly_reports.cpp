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

void remove_weekly(db::Database& db, const std::string& week_start) {
	db::execute(db, "DELETE FROM weekly_reports WHERE week_start = ?", { week_start });
}

}
