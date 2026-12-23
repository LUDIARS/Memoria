#include "applications/store.hpp"

namespace memoria::server::applications {

bool insert_pending(db::Database& db, std::string_view process_name) {
	return db.prepare("INSERT OR IGNORE INTO applications (process_name, status) VALUES (?, 'pending')").bind_all(process_name).run().changes > 0;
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

void save_failure(db::Database& db, std::string_view process_name, std::string_view error) {
	db.prepare("UPDATE applications SET status = 'error', error = ?, classified_at = datetime('now') WHERE process_name = ?").bind_all(error, process_name).run();
}

}
