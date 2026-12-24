// Domain: task-management
#include "tasks/task_ids.hpp"

#include <stdexcept>

#include "db/json_row.hpp"

namespace memoria::server::tasks {

using portus::Json;

std::int64_t local_id(db::Database& db, const std::string& actio_id, std::optional<std::int64_t> old_id) {
	const Json known = db::select_one(db, "SELECT id FROM actio_task_ids WHERE actio_id = ?", { actio_id });
	if (!known.is_null()) return static_cast<std::int64_t>(known.at("id").as_number());
	if (!old_id) return db::execute(db, "INSERT INTO actio_task_ids (actio_id) VALUES (?)", { actio_id }).last_insert_rowid;

	const Json reserved = db::select_one(db, "SELECT actio_id FROM actio_task_ids WHERE id = ?", { Json(*old_id) });
	if (!reserved.at("actio_id").as_string().empty()) throw std::runtime_error("Conflicting Actio mapping for Memoria task " + std::to_string(*old_id));
	db::execute(db, "INSERT INTO actio_task_ids (id, actio_id) VALUES (?, ?) ON CONFLICT(id) DO UPDATE SET actio_id=excluded.actio_id", { Json(*old_id), actio_id });
	return *old_id;
}

std::optional<std::string> remote_id(db::Database& db, double id) {
	const Json row = db::select_one(db, "SELECT actio_id FROM actio_task_ids WHERE id = ?", { id });
	if (!row.at("actio_id").is_string()) return std::nullopt;
	return row.at("actio_id").as_string();
}

}
