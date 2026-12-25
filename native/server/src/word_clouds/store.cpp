// Domain: word-clouds
#include "word_clouds/store.hpp"

#include <cstddef>

#include "db/json_row.hpp"
#include "db/parsed_column.hpp"
#include "js/text.hpp"

namespace memoria::server::word_clouds {

using portus::Json;

namespace {

constexpr int kListLimit = 30;
constexpr std::size_t kMaxErrorUnits = 500;

template <class T>
Json or_null(const std::optional<T>& value) {
	return value ? Json(*value) : Json();
}

Json with_result(Json row) {
	if (!row.is_null()) row.set("result", db::parsed_or_null(row.at("result_json")));
	return row;
}

}

std::int64_t insert(db::Database& db, const NewCloud& cloud) {
	return db::execute(db, "INSERT INTO word_clouds (origin, origin_dig_id, origin_bookmark_id, parent_cloud_id, parent_word, label) VALUES (?, ?, ?, ?, ?, ?)", {
		cloud.origin, or_null(cloud.dig_id), or_null(cloud.bookmark_id), or_null(cloud.parent_id), or_null(cloud.parent_word), cloud.label,
	}).last_insert_rowid;
}

void save_result(db::Database& db, double id, const Json& result) {
	db::execute(db, "UPDATE word_clouds SET status = 'done', result_json = ?, error = NULL WHERE id = ?", { result.dump(), id });
}

void fail(db::Database& db, double id, std::string_view error) {
	db::execute(db, "UPDATE word_clouds SET status = 'error', result_json = NULL, error = ? WHERE id = ?", { js::slice_units(error, kMaxErrorUnits), id });
}

std::size_t fail_interrupted(db::Database& db) {
	return static_cast<std::size_t>(db::execute(db, "UPDATE word_clouds SET status = 'error', error = ? WHERE status = 'pending'", { "Memoria の再起動で、途中で止まりました。もう一度作ってください" }).changes);
}

Json find(db::Database& db, double id) {
	return with_result(db::select_one(db, "SELECT * FROM word_clouds WHERE id = ?", { id }));
}

Json list(db::Database& db) {
	return db::select_all(db, R"sql(
		SELECT id, origin, origin_dig_id, origin_bookmark_id, parent_cloud_id, parent_word, label, status, created_at
		FROM word_clouds ORDER BY id DESC LIMIT ?)sql", { kListLimit });
}

Json latest_of_bookmark(db::Database& db, double bookmark_id) {
	return with_result(db::select_one(db, R"sql(
		SELECT * FROM word_clouds
		WHERE origin = 'bookmark' AND origin_bookmark_id = ? AND status = 'done'
		ORDER BY id DESC LIMIT 1)sql", { bookmark_id }));
}

Json list_siblings(db::Database& db, double id, const Json& parent_id) {
	return db::select_all(db, R"sql(
		SELECT id, label, status, parent_word, created_at
		FROM word_clouds
		WHERE parent_cloud_id = ? AND id != ? AND status = 'done'
		ORDER BY id DESC)sql", { parent_id, id });
}

std::optional<double> parent_of(db::Database& db, double id) {
	const Json row = db::select_one(db, "SELECT parent_cloud_id FROM word_clouds WHERE id = ?", { id });
	const double parent = row.at("parent_cloud_id").as_number();
	if (parent == 0) return std::nullopt;
	return parent;
}

std::vector<double> children_of(db::Database& db, double id) {
	std::vector<double> ids;
	const Json rows = db::select_all(db, "SELECT id FROM word_clouds WHERE parent_cloud_id = ? AND status = 'done'", { id });
	for (const Json& row : rows.items()) ids.push_back(row.at("id").as_number());
	return ids;
}

}
