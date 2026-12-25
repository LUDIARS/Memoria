// Domain: books
#include "books/shelf.hpp"

#include <array>
#include <utility>

#include <portus/util.hpp>

#include "books/candidate.hpp"
#include "books/names.hpp"
#include "db/json_row.hpp"
#include "js/coerce.hpp"

namespace memoria::server::books {

using portus::Json;

namespace {

std::optional<double> number_of(const Json& value) {
	return value.is_number() ? std::optional(value.as_number()) : std::nullopt;
}

Book book_of(const Json& row) {
	const auto text = [&](const char* column) { return js::string_only(row.at(column)); };
	return {
		.id = row.at("id").as_number(), .isbn13 = text("isbn13"), .asin = text("asin"), .title = row.at("title").as_string(), .authors = read_list(row.at("authors_json").as_string()),
		.publisher = text("publisher"), .series = text("series"), .published_on = text("published_on"), .rating = number_of(row.at("rating")), .review = text("review"),
		.tags = read_list(row.at("tags_json").as_string()), .read_on = text("read_on"), .cover_url = text("cover_url"), .source = row.at("source").as_string(),
		.created_at = row.at("created_at").as_string(), .updated_at = row.at("updated_at").as_string(),
	};
}

std::optional<Book> first_book(db::Database& db, const char* sql, const Json& value) {
	const Json row = db::select_one(db, sql, { value });
	return row.is_null() ? std::nullopt : std::optional(book_of(row));
}

Json isbn_column(const Json& written) {
	return written.is_string() ? json_or_null(normalize_isbn13(written.as_string())) : Json();
}

Json list_column(const Json& written) {
	return written.is_array() ? written.dump() : "[]";
}

}

std::vector<std::string> read_list(const std::string& json) {
	std::vector<std::string> out;
	try {
		const Json parsed = Json::parse(json);
		for (const Json& item : parsed.items()) {
			if (item.is_string()) out.push_back(item.as_string());
		}
	} catch (const portus::JsonError&) {
		//手で壊した列は、空とみなす
	}
	return out;
}

Json to_json(const Book& book) {
	return Json::object({
		{ "id", book.id }, { "isbn13", json_or_null(book.isbn13) }, { "asin", json_or_null(book.asin) }, { "title", book.title }, { "authors", json_list(book.authors) },
		{ "publisher", json_or_null(book.publisher) }, { "series", json_or_null(book.series) }, { "publishedOn", json_or_null(book.published_on) }, { "rating", json_or_null(book.rating) },
		{ "review", json_or_null(book.review) }, { "tags", json_list(book.tags) }, { "readOn", json_or_null(book.read_on) }, { "coverUrl", json_or_null(book.cover_url) },
		{ "source", book.source }, { "createdAt", book.created_at }, { "updatedAt", book.updated_at },
	});
}

std::vector<Book> list(db::Database& db, const Filter& filter) {
	std::string where;
	std::vector<Json> values;
	const auto add = [&](const char* condition) { where += (where.empty() ? " WHERE " : " AND ") + std::string(condition); };
	if (filter.min_rating) {
		add("rating IS NOT NULL AND rating >= ?");
		values.emplace_back(*filter.min_rating);
	}
	if (!filter.words.empty()) {
		add("(title LIKE ? OR authors_json LIKE ? OR IFNULL(review, '') LIKE ? OR tags_json LIKE ?)");
		values.insert(values.end(), 4, "%" + filter.words + "%");
	}
	if (!filter.tag.empty()) {
		add("tags_json LIKE ?");
		values.emplace_back("%\"" + filter.tag + "\"%");
	}
	values.emplace_back(filter.limit);
	values.emplace_back(filter.offset);
	const std::string sql = "SELECT * FROM books" + where + " ORDER BY (rating IS NULL), rating DESC, IFNULL(read_on, '') DESC, id DESC LIMIT ? OFFSET ?";
	const Json rows = db::select_all(db, sql.c_str(), values);
	std::vector<Book> out;
	for (const Json& row : rows.items()) out.push_back(book_of(row));
	return out;
}

Json counts(db::Database& db) {
	const Json row = db::select_one(db, "SELECT COUNT(*) AS total, SUM(CASE WHEN rating >= 4 THEN 1 ELSE 0 END) AS favorites, SUM(CASE WHEN rating IS NOT NULL THEN 1 ELSE 0 END) AS rated FROM books");
	return Json::object({ { "total", row.at("total") }, { "favorites", row.at("favorites").as_number() }, { "rated", row.at("rated").as_number() } });
}

std::optional<Book> find(db::Database& db, double id) {
	return first_book(db, "SELECT * FROM books WHERE id = ?", id);
}

std::optional<Book> find_same(db::Database& db, const std::optional<std::string>& isbn13, const std::string& title) {
	if (isbn13) {
		if (std::optional<Book> same = first_book(db, "SELECT * FROM books WHERE isbn13 = ?", *isbn13)) return same;
	}
	return first_book(db, "SELECT * FROM books WHERE title_key = ? ORDER BY id LIMIT 1", title_key(title));
}

std::set<std::string> owned_title_keys(db::Database& db) {
	std::set<std::string> keys;
	const Json rows = db::select_all(db, "SELECT title_key FROM books");
	for (const Json& row : rows.items()) keys.insert(row.at("title_key").as_string());
	return keys;
}

Book insert(db::Database& db, const Json& written, std::int64_t now_ms) {
	const std::string now = portus::iso_time(now_ms);
	const std::string& title = written.at("title").as_string();
	const Json* const source = written.find("source");
	const auto result = db::execute(db, "INSERT INTO books (isbn13, asin, title, title_key, authors_json, publisher, series, published_on, rating, review, tags_json, read_on, cover_url, source, created_at, updated_at)"
		" VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)", {
		isbn_column(written.at("isbn13")), written.at("asin"), title, title_key(title), list_column(written.at("authors")), written.at("publisher"), written.at("series"), written.at("publishedOn"),
		written.at("rating"), written.at("review"), list_column(written.at("tags")), written.at("readOn"), written.at("coverUrl"), source ? *source : Json("manual"), now, now,
	});
	return find(db, static_cast<double>(result.last_insert_rowid)).value();
}

std::optional<Book> update(db::Database& db, double id, const Json& patch, std::int64_t now_ms) {
	static constexpr std::array<std::pair<const char*, const char*>, 9> kColumns = { {
		{ "asin", "asin" }, { "publisher", "publisher" }, { "series", "series" }, { "publishedOn", "published_on" }, { "rating", "rating" }, { "review", "review" },
		{ "readOn", "read_on" }, { "coverUrl", "cover_url" }, { "source", "source" },
	} };
	std::string sets;
	std::vector<Json> values;
	const auto set = [&](const char* column, Json value) {
		sets += std::string(column) + " = ?, ";
		values.push_back(std::move(value));
	};
	for (const auto& [key, column] : kColumns) {
		if (const Json* value = patch.find(key)) set(column, *value);
	}
	if (const Json* isbn = patch.find("isbn13")) set("isbn13", isbn_column(*isbn));
	if (const Json* title = patch.find("title")) {
		set("title", *title);
		set("title_key", title_key(title->as_string()));
	}
	if (const Json* authors = patch.find("authors")) set("authors_json", list_column(*authors));
	if (const Json* tags = patch.find("tags")) set("tags_json", list_column(*tags));
	if (!values.empty()) {
		values.emplace_back(portus::iso_time(now_ms));
		values.emplace_back(id);
		db::execute(db, ("UPDATE books SET " + sets + "updated_at = ? WHERE id = ?").c_str(), values);
	}
	return find(db, id);
}

bool is_isbn_taken(db::Database& db, const Json& written, std::optional<double> own_id) {
	const Json isbn = isbn_column(written);
	if (isbn.is_null()) return false;
	const Json row = db::select_one(db, "SELECT id FROM books WHERE isbn13 = ?", { isbn });
	return !row.is_null() && row.at("id").as_number() != own_id;
}

void touch(db::Database& db, double id, std::int64_t now_ms) {
	db::execute(db, "UPDATE books SET updated_at = ? WHERE id = ?", { portus::iso_time(now_ms), id });
}

bool remove(db::Database& db, double id) {
	return db::execute(db, "DELETE FROM books WHERE id = ?", { id }).changes > 0;
}

}
