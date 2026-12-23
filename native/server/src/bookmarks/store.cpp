#include "bookmarks/store.hpp"

#include <cmath>
#include <utility>

#include <portus/text.hpp>

#include "db/json_row.hpp"

namespace memoria::server::bookmarks {

using lapilli::sqlite::Transaction;
using lapilli::sqlite::TransactionMode;
using portus::Json;

namespace {

constexpr int kAccessLimit = 50;
constexpr std::size_t kMaxJsonDepth = 256;

const char* order_by(std::string_view sort) {
	if (sort == "created_asc") return "b.created_at ASC";
	if (sort == "accessed_desc") return "COALESCE(b.last_accessed_at, b.created_at) DESC";
	if (sort == "accessed_asc") return "COALESCE(b.last_accessed_at, b.created_at) ASC";
	if (sort == "title_asc") return "b.title ASC";
	return "b.created_at DESC";
}

//"FROM …" から "WHERE …" まで。値は values へ足す
std::string from_clause(const Filter& filter, std::vector<Json>& values) {
	std::string joins;
	std::string conditions;
	if (filter.category) {
		joins = " JOIN bookmark_categories bc ON bc.bookmark_id = b.id";
		conditions = " WHERE bc.category = ?";
		values.emplace_back(*filter.category);
	}
	if (filter.search) {
		conditions += conditions.empty() ? " WHERE " : " AND ";
		conditions += "(b.title LIKE ? OR b.url LIKE ? OR COALESCE(b.summary, '') LIKE ?)";
		values.insert(values.end(), 3, Json("%" + *filter.search + "%"));
	}
	return " FROM bookmarks b" + joins + conditions;
}

Json with_categories(db::Database& db, Json row) {
	Json names = Json::array();
	db.prepare("SELECT category FROM bookmark_categories WHERE bookmark_id = ? ORDER BY category").bind_double(1, row.at("id").as_number())
		.for_each([&](const auto& found) { names.push_back(found.column_text(0)); });
	row.set("categories", std::move(names));
	return row;
}

void add_categories(db::Database& db, std::int64_t id, const std::vector<std::string>& names) {
	db::Statement insert = db.prepare("INSERT OR IGNORE INTO bookmark_categories (bookmark_id, category) VALUES (?, ?)");
	for (const std::string& name : names) {
		const std::string_view trimmed = portus::ecma_trim(name);
		if (!trimmed.empty()) insert.bind_all(id, trimmed).run();
	}
}

//要約の結果で上書きする。値の無いものは消える
void replace_summary(db::Database& db, double id, const std::optional<std::string>& text, const char* status, const std::optional<std::string>& error,
	const std::vector<std::string>& categories) {
	Transaction transaction(db);
	db.prepare("UPDATE bookmarks SET summary = ?, status = ?, error = ?, updated_at = datetime('now') WHERE id = ?").bind_all(text, status, error, id).run();
	db.prepare("DELETE FROM bookmark_categories WHERE bookmark_id = ?").bind_all(id).run();
	add_categories(db, static_cast<std::int64_t>(id), categories);
	transaction.commit();
}

Json parsed_or_null(const Json& text) {
	try {
		return text.is_string() ? Json::parse(text.as_string(), kMaxJsonDepth) : Json();
	} catch (const portus::JsonError&) {
		return Json();
	}
}

}

Json list(db::Database& db, const Filter& filter, std::string_view sort, const std::optional<Page>& page) {
	std::vector<Json> values;
	std::string sql = "SELECT b.*" + from_clause(filter, values) + " ORDER BY " + order_by(sort);
	if (page) {
		sql += " LIMIT ? OFFSET ?";
		values.emplace_back(std::floor(page->limit));
		values.emplace_back(std::floor(page->offset));
	}
	const Json rows = db::select_all(db, sql.c_str(), values);
	Json out = Json::array();
	for (const Json& row : rows.items()) out.push_back(with_categories(db, row));
	return out;
}

std::int64_t count(db::Database& db, const Filter& filter) {
	std::vector<Json> values;
	db::Statement statement = db.prepare("SELECT COUNT(DISTINCT b.id)" + from_clause(filter, values));
	db::bind_json(statement, values);
	return statement.first([](const auto& row) { return row.column_int64(0); }).value_or(0);
}

Json find(db::Database& db, double id) {
	Json row = db::select_one(db, "SELECT * FROM bookmarks WHERE id = ?", { id });
	return row.is_null() ? row : with_categories(db, std::move(row));
}

std::optional<std::int64_t> find_by_url(db::Database& db, std::string_view url) {
	return db.prepare("SELECT id FROM bookmarks WHERE url = ? ORDER BY id DESC LIMIT 1").bind_all(url).first([](const auto& row) { return row.column_int64(0); });
}

std::int64_t insert(db::Database& db, const NewBookmark& bookmark) {
	Transaction transaction(db);
	const std::int64_t id = db.prepare("INSERT INTO bookmarks (url, title, html_path) VALUES (?, ?, ?)")
		.bind_all(bookmark.url, bookmark.title, bookmark.html_file).run().last_insert_rowid;
	record_access(db, id);
	transaction.commit();
	return id;
}

std::int64_t insert_imported(db::Database& db, const ImportedBookmark& bookmark) {
	Transaction transaction(db);
	const std::int64_t id = db.prepare(R"sql(
		INSERT INTO bookmarks (url, title, html_path, summary, memo, status, created_at, updated_at, last_accessed_at, access_count)
		VALUES (?, ?, ?, ?, ?, 'done', datetime('now'), datetime('now'), NULL, 0))sql")
		.bind_all(bookmark.url, bookmark.title, bookmark.html_file, bookmark.summary, bookmark.memo).run().last_insert_rowid;
	add_categories(db, id, bookmark.categories);
	transaction.commit();
	return id;
}

void update(db::Database& db, double id, const std::optional<std::string>& memo, const std::optional<std::vector<std::string>>& categories) {
	Transaction transaction(db);
	if (memo) db.prepare("UPDATE bookmarks SET memo = ?, updated_at = datetime('now') WHERE id = ?").bind_all(*memo, id).run();
	if (categories) {
		db.prepare("DELETE FROM bookmark_categories WHERE bookmark_id = ?").bind_all(id).run();
		add_categories(db, static_cast<std::int64_t>(id), *categories);
	}
	transaction.commit();
}

void mark_summary_pending(db::Database& db, double id) {
	db.prepare("UPDATE bookmarks SET status = 'pending', error = NULL, updated_at = datetime('now') WHERE id = ?").bind_all(id).run();
}

void save_summary(db::Database& db, double id, const Summary& summary) {
	replace_summary(db, id, summary.text, "done", std::nullopt, summary.categories);
}

void fail_summary(db::Database& db, double id, std::string_view error) {
	replace_summary(db, id, std::nullopt, "error", std::string(error), {});
}

std::vector<double> list_pending(db::Database& db) {
	std::vector<double> ids;
	const Json rows = db::select_all(db, "SELECT id FROM bookmarks WHERE status = 'pending' ORDER BY created_at ASC");
	for (const Json& row : rows.items()) ids.push_back(row.at("id").as_number());
	return ids;
}

std::optional<std::string> remove(db::Database& db, double id) {
	std::optional<std::string> file = db.prepare("SELECT html_path FROM bookmarks WHERE id = ?").bind_all(id).first([](const auto& row) { return row.column_text(0); });
	db.prepare("DELETE FROM bookmarks WHERE id = ?").bind_all(id).run();
	return file;
}

void record_access(db::Database& db, std::int64_t id) {
	db.prepare("INSERT INTO accesses (bookmark_id) VALUES (?)").bind_all(id).run();
	db.prepare("UPDATE bookmarks SET last_accessed_at = datetime('now'), access_count = access_count + 1 WHERE id = ?").bind_all(id).run();
}

Json list_accesses(db::Database& db, double id) {
	return db::select_all(db, "SELECT id, accessed_at FROM accesses WHERE bookmark_id = ? ORDER BY accessed_at DESC LIMIT ?", { id, kAccessLimit });
}

Json latest_word_cloud(db::Database& db, double id) {
	Json row = db::select_one(db, R"sql(
		SELECT * FROM word_clouds
		WHERE origin = 'bookmark' AND origin_bookmark_id = ? AND status = 'done'
		ORDER BY id DESC LIMIT 1)sql", { id });
	if (!row.is_null()) row.set("result", parsed_or_null(row.at("result_json")));
	return row;
}

}
