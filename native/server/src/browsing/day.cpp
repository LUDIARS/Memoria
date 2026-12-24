// Domain: browsing-history
#include "browsing/day.hpp"

#include "db/json_row.hpp"

namespace memoria::server::browsing {

using portus::Json;

Json pages_on(db::Database& db, const std::string& date, double limit) {
	return db::select_all(db, R"sql(
		SELECT v.url, v.title, v.first_seen_at, v.last_seen_at, v.visit_count,
		       CASE WHEN b.id IS NULL THEN 0 ELSE 1 END AS is_bookmarked,
		       b.id AS bookmark_id, b.title AS bookmark_title
		FROM page_visits v
		LEFT JOIN bookmarks b ON b.url = v.url
		WHERE date(v.last_seen_at, 'localtime') = ?
		ORDER BY v.last_seen_at DESC
		LIMIT ?)sql", { date, limit });
}

Json revisited_bookmarks_on(db::Database& db, const std::string& date, double limit) {
	return db::select_all(db, R"sql(
		SELECT b.id, b.url, b.title, b.summary, v.visit_count, v.last_seen_at, v.first_seen_at
		FROM bookmarks b
		INNER JOIN page_visits v ON v.url = b.url
		WHERE date(v.last_seen_at, 'localtime') = ?
		ORDER BY v.visit_count DESC, v.last_seen_at DESC
		LIMIT ?)sql", { date, limit });
}

Json top_domains_on(db::Database& db, const std::string& date, double limit) {
	//"://" の後ろから最初の "/" まで
	return db::select_all(db, R"sql(
		SELECT LOWER(SUBSTR(SUBSTR(url, INSTR(url, '://') + 3), 1,
		                    CASE WHEN INSTR(SUBSTR(url, INSTR(url, '://') + 3), '/') > 0
		                         THEN INSTR(SUBSTR(url, INSTR(url, '://') + 3), '/') - 1
		                         ELSE LENGTH(SUBSTR(url, INSTR(url, '://') + 3)) END
		                   )) AS domain,
		       COUNT(*) AS pages,
		       SUM(visit_count) AS visits
		  FROM page_visits
		 WHERE date(last_seen_at, 'localtime') = ?
		   AND domain != ''
		 GROUP BY domain
		 ORDER BY visits DESC, pages DESC
		 LIMIT ?)sql", { date, limit });
}

Json totals_on(db::Database& db, const std::string& date) {
	return db::select_one(db, R"sql(
		SELECT COUNT(*) AS pages, COALESCE(SUM(visit_count), 0) AS visits
		  FROM page_visits
		 WHERE date(last_seen_at, 'localtime') = ?)sql", { date });
}

}
