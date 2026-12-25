// Domain: browsing-history
#include "domains/store.hpp"

#include "db/json_row.hpp"

namespace memoria::server::domains {

using portus::Json;

namespace {

constexpr int kListLimit = 500;
constexpr const char* kUserColumns[] = { "site_name", "description", "can_do", "kind", "notes" };

//閲覧の記録を、URL のホスト (ポートも含む) ごとに数える
std::string visits_by_domain(const char* where) {
	return std::string(R"sql((
		SELECT LOWER(SUBSTR(rest, 1, CASE WHEN INSTR(rest, '/') > 0 THEN INSTR(rest, '/') - 1 ELSE LENGTH(rest) END)) AS dom, SUM(visit_count) AS visits
		  FROM (SELECT SUBSTR(url, INSTR(url, '://') + 3) AS rest, visit_count, last_seen_at FROM page_visits)
		 )sql") + where + " GROUP BY dom)";
}

}

Json find(db::Database& db, std::string_view domain) {
	return db::select_one(db, "SELECT * FROM domain_catalog WHERE domain = ?", { domain });
}

Json list_with_visits(db::Database& db, const std::optional<std::string>& search) {
	std::string sql = "SELECT c.*, COALESCE(d.visits, 0) AS visits_today, COALESCE(w.visits, 0) AS visits_week, COALESCE(t.visits, 0) AS visits_total FROM domain_catalog c"
		" LEFT JOIN " + visits_by_domain("WHERE date(last_seen_at, 'localtime') = date('now', 'localtime')") + " d ON d.dom = c.domain"
		" LEFT JOIN " + visits_by_domain("WHERE last_seen_at >= datetime('now', '-7 days')") + " w ON w.dom = c.domain"
		" LEFT JOIN " + visits_by_domain("") + " t ON t.dom = c.domain";
	std::vector<Json> values;
	if (search) {
		sql += " WHERE c.domain LIKE ? OR c.site_name LIKE ? OR c.description LIKE ? OR c.can_do LIKE ?";
		values.assign(4, "%" + *search + "%");
	}
	values.emplace_back(kListLimit);
	return db::select_all(db, (sql + " ORDER BY visits_today DESC, visits_week DESC, c.domain ASC LIMIT ?").c_str(), values);
}

std::vector<std::string> list_visited_urls(db::Database& db) {
	std::vector<std::string> urls;
	const auto add = [&](const auto& row) { urls.push_back(row.column_text(0)); };
	db.prepare("SELECT DISTINCT url FROM page_visits WHERE url <> ''").for_each(add);
	db.prepare("SELECT DISTINCT url FROM visit_events WHERE url <> '' AND url NOT IN (SELECT url FROM page_visits)").for_each(add);
	return urls;
}

bool insert_pending(db::Database& db, std::string_view domain) {
	return db.prepare("INSERT OR IGNORE INTO domain_catalog (domain, status) VALUES (?, 'pending')").bind_all(domain).run().changes > 0;
}

std::vector<std::string> list_pending(db::Database& db, int limit) {
	std::vector<std::string> names;
	db.prepare("SELECT domain FROM domain_catalog WHERE status = 'pending' ORDER BY rowid DESC LIMIT ?").bind_all(limit).for_each([&](const auto& row) { names.push_back(row.column_text(0)); });
	return names;
}

void update(db::Database& db, std::string_view domain, const Patch& patch) {
	db.prepare(R"sql(
		UPDATE domain_catalog
		   SET title = COALESCE(?, title),
		       site_name = CASE WHEN user_edited = 1 THEN site_name ELSE COALESCE(?, site_name) END,
		       description = CASE WHEN user_edited = 1 THEN description ELSE COALESCE(?, description) END,
		       can_do = CASE WHEN user_edited = 1 THEN can_do ELSE COALESCE(?, can_do) END,
		       kind = CASE WHEN user_edited = 1 THEN kind ELSE COALESCE(?, kind) END,
		       status = COALESCE(?, status), error = ?, fetched_at = datetime('now')
		 WHERE domain = ?)sql")
		.bind_all(patch.title, patch.site_name, patch.description, patch.can_do, patch.kind, patch.status, patch.error, domain)
		.run();
}

void cancel_pending(db::Database& db, std::string_view domain) {
	db.prepare("UPDATE domain_catalog SET status = 'error', error = '分類を取り消しました' WHERE domain = ? AND status = 'pending'").bind_all(domain).run();
}

void update_by_user(db::Database& db, std::string_view domain, const Json& changes) {
	std::string assignments;
	std::vector<Json> values;
	const auto assign = [&](const std::string& column, Json value) {
		assignments += column + " = ?, ";
		values.push_back(std::move(value));
	};
	for (const char* column : kUserColumns) {
		if (const Json* value = changes.find(column); value && (value->is_string() || value->is_null())) assign(column, *value);
	}
	const Json& hidden = changes.at("domain_private");
	if (hidden.is_bool() || hidden == Json(0) || hidden == Json(1)) assign("domain_private", hidden == Json(true) || hidden == Json(1) ? 1 : 0);
	if (values.empty()) return;
	values.emplace_back(domain);
	db::execute(db, ("UPDATE domain_catalog SET " + assignments + "user_edited = 1 WHERE domain = ?").c_str(), values);
}

void remove(db::Database& db, std::string_view domain) {
	db.prepare("DELETE FROM domain_catalog WHERE domain = ?").bind_all(domain).run();
}

}
