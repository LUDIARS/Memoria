// Domain: browsing-history
#include "browsing/visits.hpp"

#include "browsing/page_address.hpp"
#include "db/day_window.hpp"
#include "db/json_row.hpp"

namespace memoria::server::browsing {

using portus::Json;

void record(db::Database& db, const std::string& url, const std::optional<std::string>& title) {
	lapilli::sqlite::Transaction transaction(db);
	db.prepare(R"sql(
		INSERT INTO page_visits (url, title)
		VALUES (?, ?)
		ON CONFLICT(url) DO UPDATE SET
			title = COALESCE(NULLIF(excluded.title, ''), page_visits.title),
			last_seen_at = datetime('now'),
			visit_count = page_visits.visit_count + 1)sql")
		.bind_all(url, title).run();
	db.prepare("INSERT INTO visit_events (url, domain, title, source) VALUES (?, ?, ?, 'browser')").bind_all(url, host_of(url), title).run();
	transaction.commit();
}

Json unsaved(db::Database& db, const std::optional<std::string>& since) {
	if (!since) {
		return db::select_all(db, R"sql(
			SELECT v.url, v.title, v.first_seen_at, v.last_seen_at, v.visit_count
			FROM page_visits v
			LEFT JOIN bookmarks b ON b.url = v.url
			WHERE b.id IS NULL
				AND date(v.last_seen_at, 'localtime') = date('now', 'localtime')
			ORDER BY v.last_seen_at DESC)sql");
	}
	return db::select_all(db, R"sql(
		SELECT v.url, v.title, v.first_seen_at, v.last_seen_at, v.visit_count
		FROM page_visits v
		LEFT JOIN bookmarks b ON b.url = v.url
		WHERE b.id IS NULL
			AND v.last_seen_at >= ?
		ORDER BY v.last_seen_at DESC)sql", { *since });
}

std::int64_t count_unsaved_today(db::Database& db) {
	return db.prepare(R"sql(
		SELECT COUNT(*) AS n
		FROM page_visits v
		LEFT JOIN bookmarks b ON b.url = v.url
		WHERE b.id IS NULL
			AND date(v.last_seen_at, 'localtime') = date('now', 'localtime'))sql")
		.first([](const auto& row) { return row.column_int64(0); }).value_or(0);
}

Json recent_unsaved(db::Database& db, double days) {
	return db::select_all(db, R"sql(
		SELECT v.url, v.title, v.first_seen_at, v.last_seen_at, v.visit_count
		FROM page_visits v
		LEFT JOIN bookmarks b ON b.url = v.url
		WHERE b.id IS NULL
			AND v.last_seen_at >= datetime('now', ?)
		ORDER BY v.last_seen_at DESC)sql", { db::days_ago(days) });
}

std::vector<std::string> bookmarked_urls(db::Database& db) {
	std::vector<std::string> urls;
	db.prepare("SELECT url FROM bookmarks").for_each([&](const auto& row) { urls.push_back(row.column_text(0)); });
	return urls;
}

std::int64_t remove(db::Database& db, const std::vector<std::string>& urls) {
	std::int64_t removed = 0;
	lapilli::sqlite::Transaction transaction(db);
	db::Statement erase = db.prepare("DELETE FROM page_visits WHERE url = ?");
	for (const std::string& url : urls) removed += erase.bind_all(url).run().changes;
	transaction.commit();
	return removed;
}

std::optional<std::string> last_event_time(db::Database& db) {
	return db.prepare("SELECT visited_at FROM visit_events ORDER BY visited_at DESC LIMIT 1").first([](const auto& row) { return row.column_text(0); });
}

}
