// Domain: concordia-integration
#include "repo_watch/store.hpp"

#include <vector>

#include "db/json_row.hpp"

namespace memoria::server::repo_watch {

using portus::Json;

namespace {

std::string select(const char* rest) {
	return std::string(R"sql(
		SELECT id, provider, owner, name, html_url, default_branch, open_pr_count, open_issue_count,
		       last_commit_sha, last_commit_message, last_commit_url, last_commit_at,
		       ci_status, ci_conclusion, ci_url, ci_workflow_name, ci_run_at, fetched_at, fetch_error, sort_order, created_at
		FROM repo_watch )sql") + rest;
}

constexpr const char* kSummaryColumns[] = {
	"default_branch", "open_pr_count", "open_issue_count", "last_commit_sha", "last_commit_message", "last_commit_url", "last_commit_at",
	"ci_status", "ci_conclusion", "ci_url", "ci_workflow_name", "ci_run_at",
};

}

Json list(db::Database& db) {
	return db::select_all(db, select("ORDER BY sort_order ASC, id ASC").c_str());
}

Json stalest(db::Database& db, std::size_t limit) {
	return db::select_all(db, select("ORDER BY fetched_at ASC, id ASC LIMIT ?").c_str(), { limit });
}

Json find(db::Database& db, double id) {
	return db::select_one(db, select("WHERE id = ?").c_str(), { id });
}

std::optional<std::int64_t> add(db::Database& db, const Repo& repo) {
	const Json known = db::select_one(db, "SELECT id FROM repo_watch WHERE provider = 'github' AND owner = ? AND name = ?", { repo.owner, repo.name });
	if (!known.is_null()) return std::nullopt;
	return db::execute(db, R"sql(
		INSERT INTO repo_watch (provider, owner, name, html_url, sort_order)
		VALUES ('github', ?, ?, ?, (SELECT COALESCE(MAX(sort_order), -1) + 1 FROM repo_watch)))sql", { repo.owner, repo.name, repo.html_url() })
		.last_insert_rowid;
}

bool remove(db::Database& db, double id) {
	return db::execute(db, "DELETE FROM repo_watch WHERE id = ?", { id }).changes > 0;
}

void save_summary(db::Database& db, double id, const Summary& summary) {
	if (!summary.is_found) {
		db::execute(db, "UPDATE repo_watch SET fetch_error = ? WHERE id = ?", { summary.columns.at("fetch_error"), id });
		return;
	}
	lapilli::sqlite::Transaction transaction(db);
	std::string assignments;
	std::vector<Json> values;
	for (const char* column : kSummaryColumns) {
		const Json* value = summary.columns.find(column);
		if (!value) continue;
		assignments += std::string(column) + " = ?, ";
		values.push_back(*value);
	}
	values.push_back(summary.columns.at("fetch_error"));
	values.emplace_back(id);
	db::execute(db, ("UPDATE repo_watch SET " + assignments + "fetch_error = ?, fetched_at = datetime('now') WHERE id = ?").c_str(), values);

	for (const std::string& kind : summary.kinds) db::execute(db, "DELETE FROM repo_watch_items WHERE repo_id = ? AND kind = ?", { id, kind });
	for (const Json& item : summary.items.items()) {
		db::execute(db, "INSERT INTO repo_watch_items (repo_id, kind, number, title, html_url, state, author, updated_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?)",
			{ id, item.at("kind"), item.at("number"), item.at("title"), item.at("html_url"), item.at("state"), item.at("author"), item.at("updated_at") });
	}
	transaction.commit();
}

Json items_of(db::Database& db, double repo_id, double limit) {
	return db::select_all(db, R"sql(
		SELECT id, repo_id, kind, number, title, html_url, state, author, updated_at, fetched_at
		FROM repo_watch_items
		WHERE repo_id = ?
		ORDER BY updated_at DESC, id DESC
		LIMIT ?)sql", { repo_id, limit });
}

std::string saved_github_token(db::Database& db) {
	return db::select_one(db, "SELECT value FROM diary_settings WHERE key = 'github_token'").at("value").as_string();
}

}
