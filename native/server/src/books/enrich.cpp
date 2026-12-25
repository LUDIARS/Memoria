// Domain: books
#include "books/enrich.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include <portus/util.hpp>

#include "books/shelf.hpp"

namespace memoria::server::books {

using portus::Json;

namespace {

//著者も ISBN も無いと、新刊の相手にも薦める材料にもならない
bool lacks_bibliography(const Book& book) {
	return book.authors.empty() && !book.isbn13;
}

struct Filling {
	Json patch = Json::object();
	std::vector<std::string> names;		//画面に出す項目の名前

	void add(const char* key, const char* name, const std::optional<std::string>& current, const std::optional<std::string>& found) {
		if (current || !found || found->empty()) return;
		patch.set(key, *found);
		names.emplace_back(name);
	}
};

Filling filling_of(const Book& book, const Candidate& found) {
	Filling filling;
	if (book.authors.empty() && !found.authors.empty()) {
		filling.patch.set("authors", json_list(found.authors));
		filling.names.emplace_back("著者");
	}
	filling.add("isbn13", "ISBN", book.isbn13, found.isbn13);
	filling.add("publisher", "出版社", book.publisher, found.publisher);
	filling.add("series", "シリーズ", book.series, found.series);
	filling.add("publishedOn", "発売日", book.published_on, found.published_on);
	filling.add("coverUrl", "書影", book.cover_url, found.cover_url);
	if (!filling.names.empty() && found.source == "llm_inferred") filling.patch.set("source", found.source);
	return filling;
}

Json result_of(double id, const std::string& title, const std::vector<std::string>& filled, const std::optional<std::string>& warning) {
	return Json::object({ { "id", id }, { "title", title }, { "filled", json_list(filled) }, { "warning", json_or_null(warning) } });
}

}

std::optional<Json> enrich_book(db::SharedDatabase& database, const LookupDeps& deps, const Config& config, double id) {
	const auto read = [&] { return database.with([&](db::Database& db) { return find(db, id); }); };
	const std::optional<Book> asked = read();
	if (!asked) return std::nullopt;
	const Lookup lookup = look_up(deps, config, asked->title, asked->authors.empty() ? "" : asked->authors.front());
	const std::optional<Candidate> match = best_match(lookup.candidates, asked->title);
	return database.with([&](db::Database& db) -> std::optional<Json> {
		//聞いている間に手で直されたものを、上書きしない
		const std::optional<Book> current = find(db, id);
		if (!current) return std::nullopt;
		std::optional<Candidate> usable = match;
		//ほかの本がもう持つ ISBN は入れない (同じ ISBN は 2 冊持てない)
		if (usable && usable->isbn13 && is_isbn_taken(db, *usable->isbn13, id)) usable->isbn13.reset();
		const Filling filling = usable && current->title == asked->title ? filling_of(*current, *usable) : Filling{};
		if (!filling.names.empty()) (void)update(db, id, filling.patch, portus::now_ms());
		else if (lacks_bibliography(*current)) touch(db, id, portus::now_ms());
		return result_of(id, current->title, filling.names, lookup.warning);
	});
}

Json enrich_missing_books(db::SharedDatabase& database, const LookupDeps& deps, const Config& config) {
	constexpr double kMaxBooks = 1000;
	constexpr std::size_t kMaxTargets = 20;
	std::vector<Book> targets = database.with([&](db::Database& db) { return list(db, { .min_rating = {}, .words = {}, .tag = {}, .limit = kMaxBooks }); });
	std::erase_if(targets, [](const Book& book) { return !lacks_bibliography(book); });
	std::ranges::sort(targets, [](const Book& left, const Book& right) { return left.updated_at != right.updated_at ? left.updated_at < right.updated_at : left.id < right.id; });
	if (targets.size() > kMaxTargets) targets.resize(kMaxTargets);
	Json results = Json::array();
	for (const Book& book : targets) {
		try {
			if (std::optional<Json> result = enrich_book(database, deps, config, book.id)) results.push_back(std::move(*result));
		} catch (const std::exception&) {
			database.with([&](db::Database& db) { touch(db, book.id, portus::now_ms()); });
			results.push_back(result_of(book.id, book.title, {}, "書誌補完に失敗しました"));		//理由は画面へ出さない
		}
	}
	return Json::object({ { "targets", targets.size() }, { "results", std::move(results) } });
}

}
