// Domain: ai-hub
#include "ai_hub/seeds.hpp"

#include <utility>
#include <vector>

#include "db/json_row.hpp"
#include "db/parsed_column.hpp"

namespace memoria::server::ai_hub {

using portus::Json;

namespace {

constexpr int kMaxListed = 100;

Json with_sources(Json row) {
	Json sources = db::parsed_or_null(row.at("source_refs"));
	row.set("source_refs", sources.is_array() ? std::move(sources) : Json::array());
	return row;
}

}

std::int64_t add_seed(db::Database& db, const NewSeed& seed) {
	return db::execute(db, "INSERT INTO ai_article_seeds (title, summary, angle, source_refs, for_date, status) VALUES (?, ?, ?, ?, ?, 'pending')", {
		seed.title, seed.summary, seed.angle, seed.source_refs.items().empty() ? Json() : Json(seed.source_refs.dump()), seed.for_date,
	}).last_insert_rowid;
}

Json find_seed(db::Database& db, double id) {
	Json row = db::select_one(db, "SELECT id, title, summary, angle, source_refs, for_date, status, article_id, created_at FROM ai_article_seeds WHERE id = ?", { id });
	return row.is_null() ? row : with_sources(std::move(row));
}

Json list_seeds(db::Database& db, const std::optional<std::string>& status) {
	std::vector<Json> values;
	if (status) values.emplace_back(*status);
	values.emplace_back(kMaxListed);
	const std::string sql = std::string("SELECT id, title, summary, angle, source_refs, for_date, status, article_id, created_at FROM ai_article_seeds ")
		+ (status ? "WHERE status = ? " : "") + "ORDER BY created_at DESC LIMIT ?";
	Json out = Json::array();
	const Json rows = db::select_all(db, sql.c_str(), values);
	for (const Json& row : rows.items()) out.push_back(with_sources(row));
	return out;
}

void dismiss_seed(db::Database& db, double id) {
	db::execute(db, "UPDATE ai_article_seeds SET status = 'dismissed' WHERE id = ?", { id });
}

void finish_seed(db::Database& db, double id, const Json& article_id) {
	db::execute(db, "UPDATE ai_article_seeds SET status = 'done', article_id = ? WHERE id = ?", { article_id, id });
}

}
