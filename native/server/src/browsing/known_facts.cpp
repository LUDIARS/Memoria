// Domain: browsing-history
#include "browsing/known_facts.hpp"

#include <utility>

#include "db/json_row.hpp"

namespace memoria::server::browsing {

using portus::Json;

namespace {

Facts look_up(db::Database& db, const char* sql, const std::vector<std::string>& keys) {
	Facts found;
	db::Statement statement = db.prepare(sql);
	for (const std::string& key : keys) {
		if (found.contains(key)) continue;
		if (std::optional<Json> row = statement.bind_all(key).first(db::row_to_json)) found.emplace(key, std::move(*row));
	}
	return found;
}

}

Facts sites(db::Database& db, const std::vector<std::string>& domains) {
	return look_up(db, "SELECT * FROM domain_catalog WHERE domain = ?", domains);
}

Facts pages(db::Database& db, const std::vector<std::string>& urls) {
	return look_up(db, "SELECT * FROM page_metadata WHERE url = ?", urls);
}

const Json* find_fact(const Facts& facts, const std::optional<std::string>& key) {
	if (!key) return nullptr;
	const auto found = facts.find(*key);
	return found == facts.end() ? nullptr : &found->second;
}

Json pick(const Json* row, std::initializer_list<Pick> columns) {
	if (!row) return Json();
	Json out = Json::object();
	for (const auto& [name, column] : columns) out.set(name, row->at(column));
	return out;
}

}
