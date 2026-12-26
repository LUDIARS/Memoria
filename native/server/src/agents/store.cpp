// Domain: ai-hub
#include "agents/store.hpp"

#include <vector>

#include "db/json_row.hpp"

namespace memoria::server::agents {

using portus::Json;

namespace {

//列の名前は、呼ぶ側のコードに書いたものだけが来る (要求の中身からは作らない)
void update(db::Database& db, const std::string& table, const Json& patch, const std::string& more, const Json& id) {
	if (patch.members().empty()) return;
	std::string columns;
	std::vector<Json> values;
	for (const auto& [column, value] : patch.members()) {
		columns += (columns.empty() ? "" : ", ") + column + " = ?";
		values.push_back(value);
	}
	values.push_back(id);
	db::execute(db, ("UPDATE " + table + " SET " + columns + more + " WHERE id = ?").c_str(), values);
}

}

Json list_projects(db::Database& db) {
	return db::select_all(db, "SELECT * FROM agent_projects ORDER BY created_at ASC");
}

Json find_project(db::Database& db, double id) {
	return db::select_one(db, "SELECT * FROM agent_projects WHERE id = ?", { id });
}

std::int64_t add_project(db::Database& db, const std::string& name, const std::string& path, const Json& rules, const std::string& default_agent) {
	return db::execute(db, "INSERT INTO agent_projects (name, path, rules, default_agent) VALUES (?, ?, ?, ?)", { name, path, rules, default_agent }).last_insert_rowid;
}

void update_project(db::Database& db, double id, const Json& patch) {
	update(db, "agent_projects", patch, ", updated_at = datetime('now')", id);
}

void remove_project(db::Database& db, double id) {
	db::execute(db, "DELETE FROM agent_projects WHERE id = ?", { id });
}

Json list_runs(db::Database& db, const RunFilter& filter) {
	std::string where;
	std::vector<Json> values;
	const auto narrow = [&](const char* condition, const std::optional<double>& value) {
		if (!value) return;
		where += (where.empty() ? " WHERE " : " AND ") + std::string(condition);
		values.emplace_back(*value);
	};
	narrow("task_id = ?", filter.task_id);
	narrow("project_id = ?", filter.project_id);
	values.emplace_back(filter.limit);
	return db::select_all(db, ("SELECT * FROM agent_runs" + where + " ORDER BY started_at DESC LIMIT ?").c_str(), values);
}

Json find_run(db::Database& db, double id) {
	return db::select_one(db, "SELECT * FROM agent_runs WHERE id = ?", { id });
}

std::int64_t add_run(db::Database& db, const Json& row) {
	return db::execute(db, "INSERT INTO agent_runs (task_id, project_id, agent, model, prompt, status, log_path, mode) VALUES (?, ?, ?, ?, ?, 'pending', ?, ?)", {
		row.at("task_id"), row.at("project_id"), row.at("agent"), row.at("model"), row.at("prompt"), row.at("log_path"), row.at("mode"),
	}).last_insert_rowid;
}

Json unfinished_delegations(db::Database& db) {
	return db::select_all(db, "SELECT * FROM agent_runs WHERE mode = 'delegation' AND status IN ('pending', 'running') ORDER BY id");
}

std::size_t settle_interrupted_runs(db::Database& db, const std::string& finished_at) {
	//Concordia に渡し終えたものは、端末のタブで進んでいるので触らない
	return static_cast<std::size_t>(db::execute(db, R"sql(
		UPDATE agent_runs SET status = 'failed', finished_at = ?, summary = 'Memoria が止まったので、終わりを見届けられませんでした'
		WHERE (status = 'pending' AND mode <> 'delegation') OR (status = 'running' AND mode = 'local'))sql", { finished_at }).changes);
}

void update_run(db::Database& db, std::int64_t id, const Json& patch) {
	update(db, "agent_runs", patch, "", Json(id));
}

}
