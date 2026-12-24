// Domain: books
#include "books/suggest.hpp"

#include <algorithm>
#include <functional>
#include <future>
#include <iterator>
#include <map>
#include <optional>
#include <stdexcept>
#include <utility>

#include <lapilli/js_math.hpp>
#include <portus/util.hpp>

#include "books/book_settings.hpp"
#include "books/names.hpp"
#include "books/shelf.hpp"
#include "books/sources/google_books.hpp"
#include "books/sources/ndl.hpp"
#include "books/sources/openbd.hpp"
#include "books/sources/rakuten.hpp"
#include "books/suggest_prompt.hpp"
#include "js/coerce.hpp"
#include "js/sort_key.hpp"

namespace memoria::server::books {

using portus::Json;

namespace {

constexpr double kMaxBooks = 200;

//集める前に DB から読んでおくもの
struct Taste {
	Config config;
	std::vector<Book> favorites;
	std::vector<Book> read;
	std::vector<std::string> authors;		//良かった本に多い著者と札
	std::vector<std::string> tags;
};

std::vector<std::string> most_common(const std::vector<Book>& books, const std::vector<std::string> Book::* field, std::size_t limit) {
	std::map<std::string, int> tally;
	for (const Book& book : books) {
		for (const std::string& name : book.*field) ++tally[name];
	}
	std::vector<std::pair<std::string, int>> ranked(tally.begin(), tally.end());
	std::ranges::sort(ranked, [](const auto& left, const auto& right) { return left.second != right.second ? left.second > right.second : js::sorts_before(left.first, right.first); });
	std::vector<std::string> names;
	for (std::size_t i = 0; i < std::min(limit, ranked.size()); ++i) names.push_back(ranked[i].first);
	return names;
}

Taste read_taste(db::Database& db) {
	constexpr std::size_t kMaxAuthors = 5;		//外へ聞く回数を抑える
	constexpr std::size_t kMaxTags = 3;
	Taste taste;
	taste.config = load_config(db);
	taste.favorites = list(db, { .min_rating = taste.config.watch_min_rating, .words = {}, .tag = {}, .limit = kMaxBooks });
	taste.read = list(db, { .min_rating = {}, .words = {}, .tag = {}, .limit = kMaxBooks });
	taste.authors = most_common(taste.favorites, &Book::authors, kMaxAuthors);
	taste.tags = most_common(taste.favorites, &Book::tags, kMaxTags);
	return taste;
}

//評価と売れ筋の順位の、強いほうを 0〜0.3 点にする
double quality_bonus(const Candidate& book) {
	constexpr double kMost = 0.3;
	const auto clamped = [&](double value) { return std::max(0.0, std::min(kMost, value)); };
	const double by_rating = book.rating ? clamped(((*book.rating - 3) / 2) * kMost) : 0;
	const double by_rank = book.sales_rank ? clamped((1 - (*book.sales_rank - 1) / 20) * kMost) : 0;
	return std::max(by_rating, by_rank);
}

Draft draft_of(Candidate book, Origin origin, std::string reason) {
	const double weight = origin == Origin::llm ? 1.0 : origin == Origin::rakuten_ranking ? 0.8 : 0.6;
	const double score = weight + quality_bonus(book);
	return { std::move(book), origin, std::move(reason), score };
}

//1 度でも聞いて、全部断られたら失敗にする
class Attempts {
public:
	explicit Attempts(const portus::Logger& log) : log_(log) {}

	std::vector<Candidate> ask(const char* label, const std::function<std::vector<Candidate>()>& search) {
		Collected<Candidate> found = collect<Candidate>(log_, label, search);
		++count_;
		if (found.error) ++failed_;
		return std::move(found.items);
	}
	void fail_if_none_answered(const char* message) const {
		if (count_ > 0 && failed_ == count_) throw std::runtime_error(message);
	}

private:
	const portus::Logger& log_;
	int count_ = 0;
	int failed_ = 0;
};

//LLM の挙げた本が本当にあるか。無ければ nullopt
std::optional<Candidate> verify(const Access& access, const Sources& sources, const Proposal& proposal) {
	constexpr int kMaxHits = 5;
	const std::string wanted = title_key(proposal.title);
	if (wanted.empty()) return std::nullopt;
	const auto pick = [](const std::vector<Candidate>& hits, const std::function<bool(const std::string&)>& matches) -> std::optional<Candidate> {
		const auto hit = std::ranges::find_if(hits, [&](const Candidate& book) { return matches(title_key(book.title)); });
		return hit != hits.end() ? std::optional(*hit) : std::nullopt;
	};
	const auto is_same = [&](const std::string& key) { return key == wanted; };
	//副題の付き外れでずれることがある
	const auto is_near = [&](const std::string& key) { return !key.empty() && (key.starts_with(wanted) || wanted.starts_with(key)); };
	Attempts attempts(access.log);
	if (sources.google_books) {
		const std::vector<Candidate> hits = attempts.ask("google-verify", [&] { return search_google_books(access, { proposal.author, proposal.title, {}, kMaxHits }); });
		if (std::optional<Candidate> book = pick(hits, is_same)) return book;
		if (std::optional<Candidate> book = pick(hits, is_near)) return book;
	}
	if (sources.ndl) {
		const std::vector<Candidate> hits = attempts.ask("ndl-verify", [&] { return search_ndl(access, { {}, proposal.title, {}, kMaxHits }); });
		if (std::optional<Candidate> book = pick(hits, is_same)) return book;
	}
	attempts.fail_if_none_answered("all verification sources failed");
	return std::nullopt;
}

std::vector<Draft> from_llm(const LookupDeps& deps, const Taste& taste) {
	constexpr int kTimeoutMs = 240'000;
	const Sources sources = taste.config.usable_sources();
	if (!sources.google_books && !sources.ndl) return {};		//確かめる相手がいない
	const std::string prompt = suggest_prompt(taste.favorites, taste.read, taste.config.suggestion_count);
	const std::string reply = deps.llm.run({ .task = llm::Task::book_suggest, .prompt = prompt, .tools = {}, .timeout_ms = kTimeoutMs });
	std::vector<Draft> drafts;
	for (const Proposal& proposal : read_proposals(reply)) {
		std::optional<Candidate> book = verify(deps.access, sources, proposal);
		if (book) drafts.push_back(draft_of(std::move(*book), Origin::llm, proposal.reason.empty() ? "あなたの好みの傾向から" : proposal.reason));
	}
	return drafts;
}

std::vector<Draft> from_rakuten(const Access& access, const Taste& taste) {
	if (!taste.config.usable_sources().rakuten) return {};
	const std::string& id = taste.config.rakuten_application_id;
	std::vector<Draft> drafts;
	Attempts attempts(access.log);
	const auto add = [&](const char* label, const RakutenQuery& query, const std::string& what) {
		for (Candidate& book : attempts.ask(label, [&] { return search_rakuten(access, query); })) {
			const std::string reason = what + " の楽天売れ筋 " + js::to_string(*book.sales_rank) + " 位";
			drafts.push_back(draft_of(std::move(book), Origin::rakuten_ranking, reason));
		}
	};
	for (const std::string& author : taste.authors) add("rakuten-popular", { .application_id = id, .author = author, .title = {}, .keyword = {} }, author);
	for (const std::string& tag : taste.tags) add("rakuten-keyword", { .application_id = id, .author = {}, .title = {}, .keyword = tag }, "「" + tag + "」");
	attempts.fail_if_none_answered("all Rakuten suggestion requests failed");
	return drafts;
}

std::vector<Draft> from_google(const Access& access, const Taste& taste) {
	constexpr double kLeastRating = 4;
	constexpr double kLeastRatings = 10;
	constexpr int kMaxHits = 20;
	if (!taste.config.usable_sources().google_books) return {};
	std::vector<Draft> drafts;
	Attempts attempts(access.log);
	for (const std::string& author : taste.authors) {
		for (Candidate& book : attempts.ask("google-popular", [&] { return search_google_books(access, { author, {}, {}, kMaxHits }); })) {
			if (book.rating.value_or(0) < kLeastRating || book.rating_count.value_or(0) < kLeastRatings) continue;
			const std::string reason = author + " の高評価作 (★" + lapilli::js_math::js_to_fixed(*book.rating, 1) + " / " + js::to_string(*book.rating_count) + " 件)";
			drafts.push_back(draft_of(std::move(book), Origin::google_rating, reason));
		}
	}
	attempts.fail_if_none_answered("all Google suggestion requests failed");
	return drafts;
}

//表紙を openBD で補う。できなければそのまま
void add_covers(const Access& access, std::vector<Draft>& drafts) {
	std::vector<Candidate> books;
	for (const Draft& draft : drafts) books.push_back(draft.candidate);
	std::vector<Candidate> filled = collect<Candidate>(access.log, "openbd-suggest", [&] { return with_openbd(access, books); }).items;
	if (filled.size() != drafts.size()) return;
	for (std::size_t i = 0; i < drafts.size(); ++i) drafts[i].candidate = std::move(filled[i]);
}

Json count_by_origin(const std::vector<Draft>& drafts) {
	Json by_origin = Json::object();
	for (const Origin origin : { Origin::llm, Origin::rakuten_ranking, Origin::google_rating }) {
		by_origin.set(name_of(origin), std::ranges::count_if(drafts, [&](const Draft& draft) { return draft.origin == origin; }));
	}
	return by_origin;
}

}

std::vector<Draft> best_drafts(const std::vector<Draft>& drafts, const std::set<std::string>& owned, const std::set<std::string>& blocked, std::size_t limit) {
	std::vector<Draft> best;
	std::map<std::string, std::size_t> places;
	for (const Draft& draft : drafts) {
		const std::string key = title_key(draft.candidate.title);
		if (key.empty() || owned.contains(key) || blocked.contains(key)) continue;
		const auto [found, is_new] = places.try_emplace(key, best.size());
		if (is_new) best.push_back(draft);
		else if (draft.score > best[found->second].score) best[found->second] = draft;
	}
	std::ranges::stable_sort(best, [](const Draft& left, const Draft& right) { return left.score > right.score; });
	if (best.size() > limit) best.erase(best.begin() + static_cast<std::ptrdiff_t>(limit), best.end());
	return best;
}

Json make_suggestions(db::SharedDatabase& database, const LookupDeps& deps, std::int64_t now_ms) {
	const Taste taste = database.with(read_taste);
	const auto start = [&](const char* label, std::function<std::vector<Draft>()> work) {
		return std::async(std::launch::async, [&deps, label, work = std::move(work)] { return collect<Draft>(deps.access.log, label, work); });
	};
	std::future<Collected<Draft>> answers[] = {
		start("llm-suggest", [&] { return from_llm(deps, taste); }),
		start("rakuten-suggest", [&] { return from_rakuten(deps.access, taste); }),
		start("google-suggest", [&] { return from_google(deps.access, taste); }),
	};
	std::vector<Draft> drafts;
	Json errors = Json::array();
	for (std::future<Collected<Draft>>& answer : answers) {
		Collected<Draft> found = answer.get();
		std::ranges::move(found.items, std::back_inserter(drafts));
		if (found.error) errors.push_back(*found.error);
	}
	std::vector<Draft> best = database.with([&](db::Database& db) {
		return best_drafts(drafts, owned_title_keys(db), blocked_title_keys(db), static_cast<std::size_t>(taste.config.suggestion_count));
	});
	if (taste.config.usable_sources().openbd) add_covers(deps.access, best);
	Json suggestions = database.with([&](db::Database& db) {
		if (errors.items().empty() || !best.empty()) replace_suggestions(db, best, now_ms);
		return list_suggestions(db);
	});
	return Json::object({ { "suggestions", std::move(suggestions) }, { "generatedAt", portus::iso_time(now_ms) }, { "errors", std::move(errors) }, { "byOrigin", count_by_origin(best) } });
}

}
