// Domain: usage-trends
#include "trends/bookmarks.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "browsing/page_address.hpp"
#include "db/day_window.hpp"
#include "db/json_row.hpp"
#include "trends/day_series.hpp"
#include "trends/tally.hpp"

namespace memoria::server::trends {

using portus::Json;

namespace {

constexpr int kTopCategories = 12;
constexpr std::size_t kTopChanges = 8;
constexpr std::size_t kTopDomains = 12;

struct Change {
	double current = 0;
	double previous = 0;
};

std::unordered_map<std::string, double> counts_by_day(db::Database& db, const char* sql, double days) {
	std::unordered_map<std::string, double> counts;
	db.prepare(sql).bind_all(db::days_ago(days)).for_each([&](const auto& row) { counts.emplace(row.column_text(0), row.column_double(1)); });
	return counts;
}

double count_on(const std::unordered_map<std::string, double>& counts, const std::string& day) {
	const auto found = counts.find(day);
	return found == counts.end() ? 0 : found->second;
}

}

Json all_categories(db::Database& db) {
	return db::select_all(db, R"sql(
		SELECT category, COUNT(*) AS count
		FROM bookmark_categories
		GROUP BY category
		ORDER BY count DESC, category ASC)sql");
}

Json top_categories(db::Database& db, double days) {
	return db::select_all(db, R"sql(
		SELECT bc.category, COUNT(*) AS count
		FROM bookmark_categories bc
		JOIN bookmarks b ON b.id = bc.bookmark_id
		WHERE b.created_at >= datetime('now', ?)
		GROUP BY bc.category
		ORDER BY count DESC
		LIMIT ?)sql", { db::days_ago(days), kTopCategories });
}

Json category_changes(db::Database& db, double days) {
	Tally<Change> changes;
	db.prepare(R"sql(
		SELECT bc.category, COUNT(*) AS n
		FROM bookmark_categories bc
		JOIN bookmarks b ON b.id = bc.bookmark_id
		WHERE b.created_at >= datetime('now', ?)
		GROUP BY bc.category)sql")
		.bind_all(db::days_ago(days)).for_each([&](const auto& row) { changes[row.column_text(0)].current = row.column_double(1); });
	db.prepare(R"sql(
		SELECT bc.category, COUNT(*) AS n
		FROM bookmark_categories bc
		JOIN bookmarks b ON b.id = bc.bookmark_id
		WHERE b.created_at < datetime('now', ?)
			AND b.created_at >= datetime('now', ?)
		GROUP BY bc.category)sql")
		.bind_all(db::days_ago(days), db::days_ago(days * 2)).for_each([&](const auto& row) { changes[row.column_text(0)].previous = row.column_double(1); });

	const auto delta = [](const Change& change) { return change.current - change.previous; };
	Json out = Json::array();
	for (const auto& [category, change] : changes.top(kTopChanges, [&](const Change& a, const Change& b) {
		if (std::abs(delta(a)) != std::abs(delta(b))) return std::abs(delta(a)) > std::abs(delta(b));
		return a.current > b.current;
	})) {
		out.push_back(Json::object({ { "category", category }, { "current", change.current }, { "previous", change.previous }, { "delta", delta(change) } }));
	}
	return out;
}

Json timeline(db::Database& db, double days, std::int64_t now_ms) {
	const auto saves = counts_by_day(db, R"sql(
		SELECT date(created_at, 'localtime') AS d, COUNT(*) AS n
		FROM bookmarks
		WHERE created_at >= datetime('now', ?)
		GROUP BY d ORDER BY d ASC)sql", days);
	const auto accesses = counts_by_day(db, R"sql(
		SELECT date(accessed_at, 'localtime') AS d, COUNT(*) AS n
		FROM accesses
		WHERE accessed_at >= datetime('now', ?)
		GROUP BY d ORDER BY d ASC)sql", days);
	Json out = Json::array();
	for (const std::string& day : day_names(days, now_ms)) {
		out.push_back(Json::object({ { "date", day }, { "saves", count_on(saves, day) }, { "accesses", count_on(accesses, day) } }));
	}
	return out;
}

Json opened_domains(db::Database& db, double days) {
	Tally<double> hits;
	db.prepare(R"sql(
		SELECT b.url, COUNT(a.id) AS hits
		FROM accesses a
		JOIN bookmarks b ON b.id = a.bookmark_id
		WHERE a.accessed_at >= datetime('now', ?)
		GROUP BY b.id)sql")
		.bind_all(db::days_ago(days)).for_each([&](const auto& row) {
			const std::optional<std::string> host = browsing::host_of(row.column_text(0));
			if (host && !host->empty()) hits[*host] += row.column_double(1);
		});
	Json out = Json::array();
	for (const auto& [domain, count] : hits.top(kTopDomains, std::greater<>())) out.push_back(Json::object({ { "domain", domain }, { "hits", count } }));
	return out;
}

}
