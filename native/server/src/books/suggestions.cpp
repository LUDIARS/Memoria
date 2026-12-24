// Domain: books
#include "books/suggestions.hpp"

#include <stdexcept>

#include <portus/util.hpp>

#include "books/names.hpp"
#include "books/shelf.hpp"
#include "db/json_row.hpp"

namespace memoria::server::books {

using portus::Json;

const char* name_of(Origin origin) {
	switch (origin) {
	case Origin::llm: return "llm";
	case Origin::rakuten_ranking: return "rakuten_ranking";
	case Origin::google_rating: return "google_rating";
	}
	throw std::logic_error("unknown suggestion origin");
}

Json list_suggestions(db::Database& db) {
	constexpr double kMaxShown = 50;
	const Json rows = db::select_all(db, "SELECT * FROM book_suggestions WHERE dismissed_at IS NULL ORDER BY score DESC, id ASC LIMIT ?", { kMaxShown });
	Json out = Json::array();
	for (const Json& row : rows.items()) {
		out.push_back(Json::object({
			{ "id", row.at("id") }, { "isbn13", row.at("isbn13") }, { "title", row.at("title") }, { "authors", json_list(read_list(row.at("authors_json").as_string())) },
			{ "publisher", row.at("publisher") }, { "publishedOn", row.at("published_on") }, { "url", row.at("url") }, { "coverUrl", row.at("cover_url") }, { "origin", row.at("origin") },
			{ "reason", row.at("reason") }, { "rating", row.at("rating") }, { "ratingCount", row.at("rating_count") }, { "salesRank", row.at("sales_rank") }, { "score", row.at("score") },
			{ "generatedAt", row.at("generated_at") }, { "dismissedAt", row.at("dismissed_at") },
		}));
	}
	return out;
}

void replace_suggestions(db::Database& db, const std::vector<Draft>& drafts, std::int64_t now_ms) {
	const std::string now = portus::iso_time(now_ms);
	lapilli::sqlite::Transaction transaction(db);
	db::execute(db, "DELETE FROM book_suggestions WHERE dismissed_at IS NULL");
	for (const Draft& draft : drafts) {
		const Candidate& book = draft.candidate;
		db::execute(db, "INSERT INTO book_suggestions (isbn13, title, title_key, authors_json, publisher, published_on, url, cover_url, origin, reason, rating, rating_count, sales_rank, score, generated_at)"
			" VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)", {
			json_or_null(book.isbn13), book.title, title_key(book.title), json_list(book.authors).dump(), json_or_null(book.publisher), json_or_null(book.published_on), json_or_null(book.url),
			json_or_null(book.cover_url), name_of(draft.origin), draft.reason, json_or_null(book.rating), json_or_null(book.rating_count), json_or_null(book.sales_rank), draft.score, now,
		});
	}
	transaction.commit();
}

bool dismiss_suggestion(db::Database& db, double id, std::int64_t now_ms) {
	const Json row = db::select_one(db, "SELECT title_key, title FROM book_suggestions WHERE id = ?", { id });
	if (row.is_null()) return false;
	const std::string now = portus::iso_time(now_ms);
	lapilli::sqlite::Transaction transaction(db);
	db::execute(db, "UPDATE book_suggestions SET dismissed_at = ? WHERE id = ?", { now, id });
	db::execute(db, "INSERT OR IGNORE INTO book_suggestion_blocks (title_key, title, blocked_at) VALUES (?, ?, ?)", { row.at("title_key"), row.at("title"), now });
	transaction.commit();
	return true;
}

std::set<std::string> blocked_title_keys(db::Database& db) {
	std::set<std::string> keys;
	const Json rows = db::select_all(db, "SELECT title_key FROM book_suggestion_blocks");
	for (const Json& row : rows.items()) keys.insert(row.at("title_key").as_string());
	return keys;
}

}
