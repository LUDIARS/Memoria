// Domain: books
#include "books/lookup.hpp"

#include <algorithm>
#include <functional>
#include <set>

#include "books/llm_bibliography.hpp"
#include "books/names.hpp"
#include "books/sources/google_books.hpp"
#include "books/sources/ndl.hpp"
#include "books/sources/openbd.hpp"

namespace memoria::server::books {

using portus::Json;

namespace {

constexpr int kMaxCandidates = 10;
constexpr const char* kUnavailable = "source-unavailable";

const chains::Part kSearch{ .name = "search" };
const chains::Part kCovers{ .name = "covers", .is_required = false, .failure = kUnavailable, .after = "search" };

std::size_t count_covers(const std::vector<Candidate>& books) {
	return static_cast<std::size_t>(std::ranges::count_if(books, [](const Candidate& book) { return book.cover_url.has_value(); }));
}

//同じ本はいくつもの相手から来るので、先に来たものだけを残す
std::vector<Candidate> without_repeats(std::vector<Candidate> books) {
	std::vector<Candidate> out;
	std::set<std::string> seen;
	for (Candidate& book : books) {
		std::string key = title_key(book.title);
		if (!key.empty() && seen.insert(std::move(key)).second) out.push_back(std::move(book));
	}
	return out;
}

std::optional<std::string> warning_of(const std::vector<const char*>& failed) {
	if (failed.empty()) return std::nullopt;
	std::string names;
	for (const char* name : failed) names += (names.empty() ? "" : " / ") + std::string(name);
	return "一部の書誌ソースが応答しませんでした (" + names + ")";
}

bool is_digit(char c) {
	return c >= '0' && c <= '9';
}

}

void plan_lookup(chains::Step& step) {
	step.plan(kSearch);
	step.plan(kCovers);
}

Lookup look_up(const LookupDeps& given, const Config& config, const std::string& title, const std::string& author, chains::Step& step) {
	const LookupDeps deps = given.until(step.stop());
	const Sources sources = config.usable_sources();
	std::vector<const char*> failed;
	std::vector<Candidate> books;
	step.run(kSearch, [&](chains::Step& search) {
		std::string last_unit;
		//失敗の理由は画面へ出さない。応えなかった相手の名前だけを知らせる
		const auto ask = [&](const char* name, const char* unit_name, const char* failure, const std::function<std::vector<Candidate>()>& find_books) {
			const auto problem = search.attempt({ .name = unit_name, .failure = failure, .after = last_unit }, [&](chains::Step& unit) {
				books = find_books();
				unit.result(Json::object({ { "candidates", books.size() } }));
			});
			if (problem) failed.push_back(name);
			last_unit = unit_name;
		};
		if (sources.google_books) {
			ask("Google Books", "google", kUnavailable, [&] { return search_google_books(deps.access, { .author = {}, .title = {}, .words = author.empty() ? title : title + " " + author, .limit = kMaxCandidates }); });
		}
		if (sources.ndl && books.empty()) {
			ask("NDL サーチ", "ndl", kUnavailable, [&] { return search_ndl(deps.access, { .creator = author, .title = title, .from = {}, .limit = kMaxCandidates }); });
		}
		if (books.empty()) {
			ask("AI 補完", "guess", "llm-failed", [&] {
				std::optional<Candidate> guessed = guess_bibliography(deps, title, author);
				return guessed ? std::vector<Candidate>{ std::move(*guessed) } : std::vector<Candidate>{};
			});
		}
		books = without_repeats(std::move(books));
		search.result(Json::object({ { "candidates", books.size() } }));
	});
	const auto problem = step.attempt(kCovers, [&](chains::Step& unit) {
		const std::size_t before = count_covers(books);
		if (sources.openbd && !books.empty()) books = with_openbd(deps.access, books);
		unit.result(Json::object({ { "filled", count_covers(books) - before } }));
	});
	if (problem) failed.push_back("openBD");
	return { std::move(books), warning_of(failed) };
}

std::optional<Candidate> best_match(const std::vector<Candidate>& candidates, const std::string& title) {
	const std::string wanted = title_key(title);
	if (wanted.empty()) return std::nullopt;
	const auto same = std::ranges::find_if(candidates, [&](const Candidate& book) { return title_key(book.title) == wanted; });
	if (same != candidates.end()) return *same;
	const auto longer = std::ranges::find_if(candidates, [&](const Candidate& book) {
		const std::string key = title_key(book.title);
		if (!key.starts_with(wanted) || key.size() == wanted.size()) return false;
		return !(is_digit(wanted.back()) && is_digit(key[wanted.size()]));		//「作品 1」に「作品 10」を当てない
	});
	return longer != candidates.end() ? std::optional(*longer) : std::nullopt;
}

}
