// Domain: memo-and-diary
#include "diary/entries.hpp"

#include <utility>

#include <lapilli/js_math.hpp>

#include "db/json_row.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"

namespace memoria::server::diary {

using portus::Json;

namespace {

Json or_null(const std::optional<std::string>& value) {
	return value ? Json(*value) : Json();
}

//ファイルにあればそちら、無ければ列
Json large_value(const Json& sidecar, const char* key, const Json& column) {
	if (const Json* value = sidecar.find(key)) return *value;
	return js::truthy(column) ? parse_large_column(column.as_string()) : Json();
}

std::optional<Json> column_to_move(const Json& column) {
	if (!js::truthy(column)) return std::nullopt;
	return parse_large_column(column.as_string());
}

}

Json Entries::find(db::Database& db, const std::string& date) const {
	Json row = db::select_one(db, "SELECT * FROM diary_entries WHERE date = ?", { date });
	if (row.is_null()) return row;
	const Json sidecar = sidecars_.read(date);
	Json metrics = large_value(sidecar, "metrics", row.at("metrics_json"));
	Json commits = large_value(sidecar, "github_commits", row.at("github_commits_json"));
	row.set("metrics_json", Json());
	row.set("github_commits_json", Json());
	row.set("metrics", std::move(metrics));
	row.set("github_commits", std::move(commits));
	return row;
}

void Entries::save(db::Database& db, const EntryPatch& patch) const {
	if (!patch.large.is_empty()) sidecars_.write(patch.date, patch.large);
	const Json minutes = patch.work_minutes ? Json(lapilli::js_math::js_round(*patch.work_minutes)) : Json();
	const Json status = or_null(patch.status);
	db::execute(db, R"sql(
		INSERT INTO diary_entries (date, summary, work_content, work_minutes, highlights, notes, status, error)
		VALUES (?1, ?2, ?3, ?4, ?5, ?6, COALESCE(?7, 'pending'), ?8)
		ON CONFLICT(date) DO UPDATE SET
		  summary = COALESCE(?2, summary),
		  work_content = COALESCE(?3, work_content),
		  work_minutes = COALESCE(?4, work_minutes),
		  highlights = COALESCE(?5, highlights),
		  notes = COALESCE(?6, notes),
		  status = COALESCE(?7, status),
		  error = ?8,
		  updated_at = datetime('now'))sql",
		{ patch.date, or_null(patch.summary), or_null(patch.work_content), minutes, or_null(patch.highlights), or_null(patch.notes), status, or_null(patch.error) });
}

void Entries::remove(db::Database& db, const std::string& date) const {
	db::execute(db, "DELETE FROM diary_entries WHERE date = ?", { date });
	sidecars_.remove(date);
}

std::size_t Entries::move_large_columns_to_files(db::Database& db) const {
	const Json rows = db::select_all(db, R"sql(
		SELECT date, metrics_json, github_commits_json FROM diary_entries
		WHERE metrics_json IS NOT NULL OR github_commits_json IS NOT NULL)sql");
	if (rows.items().empty()) return 0;
	std::size_t moved = 0;
	lapilli::sqlite::Transaction transaction(db);
	for (const Json& row : rows.items()) {
		const std::string& date = row.at("date").as_string();
		if (!http::looks_like_date(date)) continue;		//ファイル名にできない。どこからも読まれない行なので、そのまま残す
		sidecars_.write(date, { .metrics = column_to_move(row.at("metrics_json")), .github_commits = column_to_move(row.at("github_commits_json")) });
		db::execute(db, "UPDATE diary_entries SET metrics_json = NULL, github_commits_json = NULL WHERE date = ?", { date });
		++moved;
	}
	transaction.commit();
	return moved;
}

Json list_entries(db::Database& db, const std::string& start, const std::string& end) {
	return db::select_all(db, R"sql(
		SELECT date, status, summary, notes, work_content, work_minutes, updated_at
		FROM diary_entries
		WHERE date >= ? AND date <= ?
		ORDER BY date ASC)sql", { start, end });
}

}
