// Domain: daily-briefing
#include "recommendations/store.hpp"

#include <cstddef>
#include <stdexcept>

#include "db/json_row.hpp"
#include "js/text.hpp"

namespace memoria::server::recommendations {

using portus::Json;

namespace {

constexpr std::size_t kMaxErrorUnits = 4000;

}

Json latest_done(db::Database& db) {
	return db::select_one(db, "SELECT * FROM recommendation_runs WHERE status = 'done' ORDER BY started_at DESC LIMIT 1");
}

Json find_run(db::Database& db, double id) {
	return db::select_one(db, "SELECT * FROM recommendation_runs WHERE id = ?", { id });
}

Json list_runs(db::Database& db, double limit) {
	return db::select_all(db, R"sql(
		SELECT id, started_at, finished_at, status, error, model_sonnet, model_opus, duration_ms, result_count
		FROM recommendation_runs
		ORDER BY started_at DESC
		LIMIT ?)sql", { limit });
}

bool has_running(db::Database& db) {
	return !db::select_one(db, "SELECT id FROM recommendation_runs WHERE status = 'running' LIMIT 1").is_null();
}

std::int64_t insert_run(db::Database& db) {
	return db::execute(db, "INSERT INTO recommendation_runs (status) VALUES ('running')").last_insert_rowid;
}

void complete_run(db::Database& db, std::int64_t id, const Outcome& outcome) {
	db::execute(db, R"sql(
		UPDATE recommendation_runs
		   SET status = 'done',
		       finished_at = datetime('now'),
		       agent_logs_json = ?,
		       results_json = ?,
		       model_sonnet = ?,
		       model_opus = ?,
		       result_count = ?,
		       duration_ms = CAST((julianday('now') - julianday(started_at)) * 86400000 AS INTEGER)
		 WHERE id = ? AND status = 'running')sql", {
		outcome.log.dump(), outcome.items.dump(), outcome.agent_model, outcome.synthesis_model, outcome.items.items().size(), id,
	});
}

void fail_run(db::Database& db, std::int64_t id, std::string_view error) {
	db::execute(db, R"sql(
		UPDATE recommendation_runs
		   SET status = 'error',
		       error = ?,
		       finished_at = datetime('now'),
		       duration_ms = CAST((julianday('now') - julianday(started_at)) * 86400000 AS INTEGER)
		 WHERE id = ? AND status = 'running')sql", { js::slice_units(error, kMaxErrorUnits), id });
}

void fail_interrupted_runs(db::Database& db) {
	db::execute(db, R"sql(
		UPDATE recommendation_runs
		   SET status = 'error',
		       error = 'interrupted by restart',
		       finished_at = datetime('now')
		 WHERE status = 'running')sql", {});
}

std::int64_t cancel_running(db::Database& db, std::string_view reason) {
	return db::execute(db, R"sql(
		UPDATE recommendation_runs
		   SET status = 'cancelled',
		       error = ?,
		       finished_at = datetime('now'),
		       duration_ms = CAST((julianday('now') - julianday(started_at)) * 86400000 AS INTEGER)
		 WHERE status = 'running')sql", { js::slice_units(reason, kMaxErrorUnits) }).changes;
}

Json list_not_useful(db::Database& db) {
	return db::select_all(db, R"sql(
		SELECT id, stable_key, title, url, reason, created_at, updated_at
		FROM recommendation_not_useful
		ORDER BY created_at DESC, id DESC)sql");
}

Json save_not_useful(db::Database& db, const NotUseful& item) {
	const std::string stable_key = "url:" + item.url;
	db::execute(db, R"sql(
		INSERT INTO recommendation_not_useful (stable_key, title, url, reason)
		VALUES (?, ?, ?, ?)
		ON CONFLICT(stable_key) DO UPDATE SET
			title = excluded.title,
			url = excluded.url,
			reason = excluded.reason,
			updated_at = datetime('now'))sql", { stable_key, item.title, item.url, item.reason });
	Json row = db::select_one(db, R"sql(
		SELECT id, stable_key, title, url, reason, created_at, updated_at
		FROM recommendation_not_useful
		WHERE stable_key = ?)sql", { stable_key });
	if (row.is_null()) throw std::runtime_error("the saved recommendation_not_useful row is gone");
	return row;
}

}
