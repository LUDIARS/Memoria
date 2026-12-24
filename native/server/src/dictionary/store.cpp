// Domain: memo-and-diary
#include "dictionary/store.hpp"

#include <vector>

#include <portus/text.hpp>

#include "db/json_row.hpp"

namespace memoria::server::dictionary {

using portus::Json;

namespace {

Json text_or_null(const Json& value) {
	return value.is_string() ? value : Json();
}

}

Json list(db::Database& db, const std::string& search) {
	std::string sql = R"sql(
		SELECT e.*, COALESCE(l.link_count, 0) AS link_count
		FROM dictionary_entries e
		LEFT JOIN (SELECT entry_id, COUNT(*) AS link_count FROM dictionary_links GROUP BY entry_id) l ON l.entry_id = e.id)sql";
	std::vector<Json> values;
	if (!search.empty()) {
		sql += " WHERE e.term LIKE ? OR e.definition LIKE ? OR e.notes LIKE ?";
		values.assign(3, "%" + search + "%");
	}
	return db::select_all(db, (sql + " ORDER BY e.updated_at DESC").c_str(), values);
}

Json find(db::Database& db, double id) {
	Json entry = db::select_one(db, "SELECT * FROM dictionary_entries WHERE id = ?", { id });
	if (!entry.is_null()) {
		entry.set("links", db::select_all(db, "SELECT source_kind, source_id, added_at FROM dictionary_links WHERE entry_id = ? ORDER BY added_at DESC", { id }));
	}
	return entry;
}

std::optional<std::int64_t> find_by_term(db::Database& db, std::string_view term) {
	return db.prepare("SELECT id FROM dictionary_entries WHERE term = ?").bind_all(term).first([](const auto& row) { return row.column_int64(0); });
}

std::int64_t insert(db::Database& db, const std::string& term, const Json& definition, const Json& notes) {
	return db::execute(db, "INSERT INTO dictionary_entries (term, definition, notes) VALUES (?, ?, ?)", { term, text_or_null(definition), text_or_null(notes) }).last_insert_rowid;
}

void update(db::Database& db, double id, const Json& changes) {
	std::string assignments;
	std::vector<Json> values;
	const auto assign = [&](const char* column, Json value) {
		assignments += std::string(column) + " = ?, ";
		values.push_back(std::move(value));
	};
	if (const Json* term = changes.find("term"); term && term->is_string()) assign("term", portus::ecma_trim(term->as_string()));
	for (const char* column : { "definition", "notes" }) {
		if (const Json* value = changes.find(column); value && (value->is_string() || value->is_null())) assign(column, *value);
	}
	if (values.empty()) return;
	values.emplace_back(id);
	db::execute(db, ("UPDATE dictionary_entries SET " + assignments + "updated_at = datetime('now') WHERE id = ?").c_str(), values);
}

void remove(db::Database& db, double id) {
	db::execute(db, "DELETE FROM dictionary_entries WHERE id = ?", { id });
}

void add_link(db::Database& db, double entry_id, const Link& link) {
	db::execute(db, "INSERT OR IGNORE INTO dictionary_links (entry_id, source_kind, source_id) VALUES (?, ?, ?)", { entry_id, link.source_kind, link.source_id });
}

void remove_link(db::Database& db, double entry_id, const Link& link) {
	db::execute(db, "DELETE FROM dictionary_links WHERE entry_id = ? AND source_kind = ? AND source_id = ?", { entry_id, link.source_kind, link.source_id });
}

}
