// Domain: books
#include "books/releases.hpp"

#include <portus/util.hpp>

#include "books/names.hpp"
#include "books/shelf.hpp"
#include "db/json_row.hpp"

namespace memoria::server::books {

using portus::Json;

namespace {

Json shown(const Json& row) {
	return Json::object({
		{ "id", row.at("id") }, { "watchKind", row.at("watch_kind") }, { "watchValue", row.at("watch_value") }, { "isbn13", row.at("isbn13") }, { "title", row.at("title") },
		{ "authors", json_list(read_list(row.at("authors_json").as_string())) }, { "publisher", row.at("publisher") }, { "publishedOn", row.at("published_on") }, { "url", row.at("url") },
		{ "coverUrl", row.at("cover_url") }, { "source", row.at("source") }, { "foundAt", row.at("found_at") }, { "notifiedAt", row.at("notified_at") }, { "dismissedAt", row.at("dismissed_at") },
	});
}

Json shown_rows(const Json& rows) {
	Json out = Json::array();
	for (const Json& row : rows.items()) out.push_back(shown(row));
	return out;
}

}

std::optional<Json> record_release(db::Database& db, const WatchTarget& target, const Candidate& candidate, std::int64_t now_ms) {
	const auto result = db::execute(db, "INSERT OR IGNORE INTO book_new_releases (watch_kind, watch_value, isbn13, title, title_key, authors_json, publisher, published_on, url, cover_url, source, found_at)"
		" VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)", {
		name_of(target.kind), target.value, json_or_null(candidate.isbn13), candidate.title, title_key(candidate.title), json_list(candidate.authors).dump(), json_or_null(candidate.publisher),
		json_or_null(candidate.published_on), json_or_null(candidate.url), json_or_null(candidate.cover_url), candidate.source, portus::iso_time(now_ms),
	});
	if (result.changes == 0) return std::nullopt;
	return shown(db::select_one(db, "SELECT * FROM book_new_releases WHERE id = ?", { static_cast<double>(result.last_insert_rowid) }));
}

Json list_releases(db::Database& db, double limit) {
	return shown_rows(db::select_all(db, "SELECT * FROM book_new_releases WHERE dismissed_at IS NULL ORDER BY IFNULL(published_on, '') DESC, found_at DESC LIMIT ?", { limit }));
}

bool dismiss_release(db::Database& db, double id, std::int64_t now_ms) {
	return db::execute(db, "UPDATE book_new_releases SET dismissed_at = ? WHERE id = ?", { portus::iso_time(now_ms), id }).changes > 0;
}

Json unannounced_releases(db::Database& db, double limit) {
	return shown_rows(db::select_all(db, "SELECT * FROM book_new_releases WHERE notified_at IS NULL AND dismissed_at IS NULL ORDER BY found_at ASC LIMIT ?", { limit }));
}

void mark_announced(db::Database& db, const std::vector<double>& ids, std::int64_t now_ms) {
	const std::string now = portus::iso_time(now_ms);
	lapilli::sqlite::Transaction transaction(db);
	for (const double id : ids) db::execute(db, "UPDATE book_new_releases SET notified_at = ? WHERE id = ?", { now, id });
	transaction.commit();
}

}
