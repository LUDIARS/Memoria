// Domain: books
#include "books/enrich.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include <portus/util.hpp>

#include "books/shelf.hpp"
#include "chains/side_by_side.hpp"

namespace memoria::server::books {

using portus::Json;

namespace {

constexpr std::size_t kBatch = 5;

const chains::Part kSaved{ .name = "saved", .failure = "storage-failed", .after = "covers", .effect = portus::UnitEffect::committed };

chains::Part batch_part(std::size_t index) {
	return { .name = "books", .key = std::to_string(index + 1), .is_required = false, .failure = "source-unavailable", .effect = portus::UnitEffect::committed };
}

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

std::vector<Book> missing_books(db::SharedDatabase& database) {
	constexpr double kMaxBooks = 1000;
	constexpr std::size_t kMaxTargets = 20;
	std::vector<Book> targets = database.with([&](db::Database& db) { return list(db, { .min_rating = {}, .words = {}, .tag = {}, .limit = kMaxBooks }); });
	std::erase_if(targets, [](const Book& book) { return !lacks_bibliography(book); });
	std::ranges::sort(targets, [](const Book& left, const Book& right) { return left.updated_at != right.updated_at ? left.updated_at < right.updated_at : left.id < right.id; });
	if (targets.size() > kMaxTargets) targets.resize(kMaxTargets);
	return targets;
}

}

std::optional<Json> enrich_book(db::SharedDatabase& database, const LookupDeps& deps, const Config& config, double id, chains::Step& step) {
	plan_lookup(step);
	step.plan(kSaved);
	const std::optional<Book> asked = database.with([&](db::Database& db) { return find(db, id); });
	if (!asked) return std::nullopt;
	const Lookup lookup = look_up(deps, config, asked->title, asked->authors.empty() ? "" : asked->authors.front(), step);
	const std::optional<Candidate> match = best_match(lookup.candidates, asked->title);
	return step.run(kSaved, [&](chains::Step& unit) {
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
			unit.result(Json::object({ { "filled", json_list(filling.names) } }));
			return result_of(id, current->title, filling.names, lookup.warning);
		});
	});
}

Json enrich_missing_books(db::SharedDatabase& database, const LookupDeps& deps, const Config& config, std::size_t at_once, chains::Step& step) {
	const std::vector<Book> targets = missing_books(database);
	std::vector<Json> results(targets.size());
	const auto fill_batch = [&](std::size_t first, chains::Step& unit) {
		const std::size_t end = std::min(first + kBatch, targets.size());
		std::size_t filled = 0;
		std::size_t failed = 0;
		for (std::size_t i = first; i < end; ++i) {
			try {
				results[i] = unit.run_unseen([&](chains::Step& unseen) { return enrich_book(database, deps, config, targets[i].id, unseen).value_or(Json()); });
				if (!results[i].at("filled").items().empty()) ++filled;
			} catch (const std::exception&) {
				++failed;
				database.with([&](db::Database& db) { touch(db, targets[i].id, portus::now_ms()); });
				results[i] = result_of(targets[i].id, targets[i].title, {}, "書誌補完に失敗しました");		//理由は画面へ出さない
			}
		}
		if (failed == end - first) throw chains::Failure("source-unavailable", true, "書誌補完に失敗しました");
		unit.result(Json::object({ { "targets", end - first }, { "filled", filled }, { "failed", failed } }));
	};
	const std::size_t batches = (targets.size() + kBatch - 1) / kBatch;
	for (std::size_t i = 0; i < batches; ++i) step.plan(batch_part(i));
	chains::side_by_side(batches, at_once, [&](std::size_t i) { (void)step.attempt(batch_part(i), [&](chains::Step& unit) { fill_batch(i * kBatch, unit); }); });
	std::erase_if(results, [](const Json& result) { return result.is_null(); });		//途中で消された本
	return Json::object({ { "targets", targets.size() }, { "results", Json(std::move(results)) } });
}

}
