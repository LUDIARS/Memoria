// Domain: feed-ingestion
#include "rss/interests.hpp"

#include "db/json_row.hpp"

namespace memoria::server::rss {

using portus::Json;

Json list_interests(db::Database& db) {
	return db::select_all(db, "SELECT * FROM rss_interests ORDER BY created_at DESC");
}

std::vector<Interest> enabled_interests(db::Database& db) {
	std::vector<Interest> interests;
	const Json rows = db::select_all(db, "SELECT label, prompt, weight FROM rss_interests WHERE enabled = 1 ORDER BY id");
	for (const Json& row : rows.items()) interests.push_back({ row.at("label").as_string(), row.at("prompt").as_string(), row.at("weight").as_number() });
	return interests;
}

double add_interest(db::Database& db, const Interest& interest) {
	return static_cast<double>(db::execute(db, "INSERT INTO rss_interests (label, prompt, weight) VALUES (?, ?, ?)", { interest.label, interest.prompt, interest.weight }).last_insert_rowid);
}

void update_interest(db::Database& db, double id, const InterestPatch& patch) {
	const auto or_null = [](const auto& value) { return value ? Json(*value) : Json(); };
	db::execute(db, "UPDATE rss_interests SET label = COALESCE(?, label), prompt = COALESCE(?, prompt), weight = COALESCE(?, weight), enabled = COALESCE(?, enabled) WHERE id = ?",
		{ or_null(patch.label), or_null(patch.prompt), or_null(patch.weight), patch.enabled ? Json(*patch.enabled ? 1 : 0) : Json(), id });
}

bool remove_interest(db::Database& db, double id) {
	return db::execute(db, "DELETE FROM rss_interests WHERE id = ?", { id }).changes > 0;
}

}
