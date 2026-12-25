// Domain: activity-tracking
#include "applications/store.hpp"

#include "db/json_row.hpp"

namespace memoria::server::applications {

using portus::Json;

namespace {

constexpr double kMaxListed = 1000;

Json text_or_null(const Json& value) {
	return value.is_string() ? value : Json();
}

}

bool insert_pending(db::Database& db, std::string_view process_name) {
	return db.prepare("INSERT OR IGNORE INTO applications (process_name, status) VALUES (?, 'pending')").bind_all(process_name).run().changes > 0;
}

std::vector<std::string> list_pending(db::Database& db, int limit) {
	std::vector<std::string> names;
	db.prepare("SELECT process_name FROM applications WHERE status = 'pending' ORDER BY rowid DESC LIMIT ?").bind_all(limit).for_each([&](const auto& row) { names.push_back(row.column_text(0)); });
	return names;
}

void save(db::Database& db, std::string_view process_name, const Classification& found) {
	db.prepare(R"sql(
		UPDATE applications
		   SET name = CASE WHEN user_edited = 1 THEN name ELSE ? END, kind = CASE WHEN user_edited = 1 THEN kind ELSE ? END,
		       description = CASE WHEN user_edited = 1 THEN description ELSE ? END,
		       status = 'done', error = NULL, classified_at = datetime('now')
		 WHERE process_name = ?)sql")
		.bind_all(found.name, found.kind, found.description, process_name)
		.run();
}

void cancel_pending(db::Database& db, std::string_view process_name) {
	db.prepare("UPDATE applications SET status = 'error', error = '分類を取り消しました' WHERE process_name = ? AND status = 'pending'").bind_all(process_name).run();
}

void save_failure(db::Database& db, std::string_view process_name, std::string_view error) {
	db.prepare("UPDATE applications SET status = 'error', error = ?, classified_at = datetime('now') WHERE process_name = ?").bind_all(error, process_name).run();
}

void save_known(db::Database& db, std::string_view process_name, const KnownApplication& found) {
	insert_pending(db, process_name);
	db::execute(db, R"sql(
		UPDATE applications
		   SET name = CASE WHEN user_edited = 1 THEN name ELSE ? END, kind = CASE WHEN user_edited = 1 THEN kind ELSE ? END,
		       description = CASE WHEN user_edited = 1 THEN description ELSE COALESCE(?, description) END,
		       icon_url = COALESCE(?, icon_url), status = 'done', error = NULL, classified_at = datetime('now')
		 WHERE process_name = ?)sql", { found.name, found.kind, found.description, found.icon_url, process_name });
}

Json find(db::Database& db, const std::string& process_name) {
	return db::select_one(db, "SELECT * FROM applications WHERE process_name = ?", { process_name });
}

Json list(db::Database& db) {
	return db::select_all(db, "SELECT * FROM applications ORDER BY (status = 'done') DESC, classified_at DESC, process_name ASC LIMIT ?", { kMaxListed });
}

void save_edit(db::Database& db, const std::string& process_name, const Json& edit) {
	insert_pending(db, process_name);
	db::execute(db, R"sql(
		UPDATE applications
		   SET name = COALESCE(?, name), kind = COALESCE(?, kind), description = COALESCE(?, description),
		       user_edited = 1, status = 'done', classified_at = datetime('now')
		 WHERE process_name = ?)sql",
		{ text_or_null(edit.at("name")), text_or_null(edit.at("kind")), text_or_null(edit.at("description")), process_name });
}

}
