// Domain: books
#include "books/new_releases.hpp"

#include <algorithm>
#include <functional>
#include <future>
#include <iterator>
#include <utility>

#include <portus/util.hpp>

#include "books/names.hpp"
#include "books/releases.hpp"
#include "books/shelf.hpp"
#include "books/sources/google_books.hpp"
#include "books/sources/ndl.hpp"
#include "books/sources/openbd.hpp"
#include "books/sources/rakuten.hpp"
#include "js/local_time.hpp"
#include "js/utf8.hpp"

namespace memoria::server::books {

using portus::Json;

namespace {

using Search = std::function<std::vector<Candidate>()>;

std::string without_spaces(std::string_view text) {
	std::string out;
	for (std::size_t at = 0; at < text.size();) {
		if (const std::size_t space = js::whitespace_at(text, at)) {
			at += space;
		} else {
			out += text[at++];
		}
	}
	return out;
}

//「山田 太郎」と「山田太郎」は同じ人とみなす
bool is_written_by(const Candidate& book, const std::string& author) {
	const std::string wanted = without_spaces(author);
	return std::ranges::any_of(book.authors, [&](const std::string& written) {
		const std::string name = without_spaces(written);
		return name.find(wanted) != std::string::npos || wanted.find(name) != std::string::npos;
	});
}

std::vector<std::pair<const char*, Search>> searches_for(const WatchTarget& target, const Access& access, const Config& config, std::int64_t now_ms) {
	constexpr int kMaxFromNdl = 30;
	constexpr int kMaxFromOthers = 20;
	const Sources sources = config.usable_sources();
	const std::string author = target.kind == WatchKind::author ? target.value : "";
	const std::string title = target.kind == WatchKind::series ? target.value : "";
	std::vector<std::pair<const char*, Search>> searches;
	if (sources.ndl) {
		searches.emplace_back("ndl", [=, &access] { return search_ndl(access, { author, title, js::local_date_shifted(now_ms, -config.lookback_days), kMaxFromNdl }); });
	}
	if (sources.google_books) {
		searches.emplace_back("google", [=, &access] { return search_google_books(access, { author, title, {}, kMaxFromOthers, true }); });
	}
	if (sources.rakuten) {
		searches.emplace_back("rakuten", [=, &access] { return search_rakuten(access, { config.rakuten_application_id, author, title, {}, RakutenQuery::Order::newest, kMaxFromOthers }); });
	}
	return searches;
}

//使える相手の全部に、並べて聞く
std::vector<Candidate> ask_all(const WatchTarget& target, const Access& access, const Config& config, std::int64_t now_ms, std::vector<std::string>& errors) {
	std::vector<std::future<Collected<Candidate>>> answers;
	for (auto& [label, search] : searches_for(target, access, config, now_ms)) {
		answers.push_back(std::async(std::launch::async, [&access, label = label, search = std::move(search)] { return collect<Candidate>(access.log, label, search); }));
	}
	std::vector<Candidate> all;
	for (std::future<Collected<Candidate>>& answer : answers) {
		Collected<Candidate> found = answer.get();
		std::ranges::move(found.items, std::back_inserter(all));
		if (found.error) errors.push_back(std::move(*found.error));
	}
	return all;
}

std::vector<Candidate> find_candidates(const WatchTarget& target, const Access& access, const Config& config, std::int64_t now_ms, std::vector<std::string>& errors) {
	std::vector<Candidate> books = ask_all(target, access, config, now_ms, errors);
	if (!config.usable_sources().openbd || books.empty()) return books;
	Collected<Candidate> filled = collect<Candidate>(access.log, "openbd", [&] { return with_openbd(access, books); });
	if (!filled.error) return std::move(filled.items);
	errors.push_back(std::move(*filled.error));
	return books;
}

}

std::vector<Candidate> only_new(std::vector<Candidate> candidates, const WatchTarget& target, const Config& config, const std::set<std::string>& owned, std::int64_t now_ms) {
	const std::string oldest = js::local_date_shifted(now_ms, -config.lookback_days);
	const std::string newest = js::local_date_shifted(now_ms, config.lookahead_days);
	std::set<std::string> seen;
	std::vector<Candidate> out;
	for (Candidate& book : candidates) {
		if (!book.published_on) continue;		//発売日の分からないものは、新刊か決められない
		const std::string day = day_floor(*book.published_on);
		if (day < oldest || day > newest) continue;
		std::string key = title_key(book.title);
		if (key.empty() || owned.contains(key) || seen.contains(key)) continue;
		if (target.kind == WatchKind::author && !is_written_by(book, target.value)) continue;
		seen.insert(std::move(key));
		out.push_back(std::move(book));
	}
	std::ranges::stable_sort(out, [](const Candidate& left, const Candidate& right) { return *left.published_on > *right.published_on; });
	return out;
}

Json check_new_releases(db::SharedDatabase& database, const Access& access, const Config& config, std::int64_t now_ms) {
	const auto [targets, owned] = database.with([&](db::Database& db) { return std::pair(watch_targets(db, config), owned_title_keys(db)); });
	Json found = Json::array();
	Json errors = Json::array();
	for (const WatchTarget& target : targets) {
		const std::string place = std::string(name_of(target.kind)) + " target — ";
		std::vector<std::string> failures;
		try {
			const std::vector<Candidate> books = only_new(find_candidates(target, access, config, now_ms, failures), target, config, owned, now_ms);
			for (const std::string& failure : failures) errors.push_back(place + failure);
			database.with([&](db::Database& db) {
				for (const Candidate& book : books) {
					if (std::optional<Json> saved = record_release(db, target, book, now_ms)) found.push_back(std::move(*saved));
				}
			});
		} catch (const std::exception& error) {
			errors.push_back(place + error.what());
		}
	}
	return Json::object({ { "checkedTargets", targets.size() }, { "found", std::move(found) }, { "errors", std::move(errors) }, { "ranAt", portus::iso_time(now_ms) } });
}

}
