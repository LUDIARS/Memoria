// Domain: usage-trends
#include "trends/work_hours.hpp"

#include <string>
#include <unordered_map>

#include "db/json_row.hpp"
#include "trends/day_series.hpp"

namespace memoria::server::trends {

using portus::Json;

Json work_hours(db::Database& db, double days, std::int64_t now_ms) {
	std::unordered_map<std::string, double> minutes;
	db.prepare("SELECT date, work_minutes FROM diary_entries WHERE date >= ? AND work_minutes IS NOT NULL")
		.bind_all(first_day(days, now_ms)).for_each([&](const auto& row) { minutes.insert_or_assign(row.column_text(0), row.column_double(1)); });
	Json out = Json::array();
	for (const std::string& day : day_names(days, now_ms)) {
		const auto found = minutes.find(day);
		out.push_back(Json::object({ { "date", day }, { "minutes", found == minutes.end() ? Json() : Json(found->second) } }));
	}
	return out;
}

}
