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
#include "chains/side_by_side.hpp"
#include "js/local_time.hpp"
#include "js/utf8.hpp"

namespace memoria::server::books {

using portus::Json;

namespace {

constexpr std::size_t kBatch = 10;

chains::Part batch_part(std::size_t index) {
	return { .name = "targets", .key = std::to_string(index + 1), .is_required = false, .failure = "source-unavailable", .effect = portus::UnitEffect::committed };
}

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

//追いかける相手 1 つを調べた結果
struct Checked {
	std::vector<Json> found;
	std::vector<std::string> errors;
	bool is_answered = false;		//書誌の相手が 1 つでも答えた
};

//使える相手の全部に、並べて聞く
std::vector<Candidate> ask_all(const WatchTarget& target, const Access& access, const Config& config, std::int64_t now_ms, Checked& checked) {
	std::vector<std::future<Collected<Candidate>>> answers;
	for (auto& [label, search] : searches_for(target, access, config, now_ms)) {
		answers.push_back(std::async(std::launch::async, [&access, label = label, search = std::move(search)] { return collect<Candidate>(access.log, label, search); }));
	}
	checked.is_answered = answers.empty();		//使う相手が無いのは、答えなかったのとは違う
	std::vector<Candidate> all;
	for (std::future<Collected<Candidate>>& answer : answers) {
		Collected<Candidate> found = answer.get();
		std::ranges::move(found.items, std::back_inserter(all));
		if (found.error) checked.errors.push_back(std::move(*found.error));
		else checked.is_answered = true;
	}
	return all;
}

std::vector<Candidate> find_candidates(const WatchTarget& target, const Access& access, const Config& config, std::int64_t now_ms, Checked& checked) {
	std::vector<Candidate> books = ask_all(target, access, config, now_ms, checked);
	if (!config.usable_sources().openbd || books.empty()) return books;
	Collected<Candidate> filled = collect<Candidate>(access.log, "openbd", [&] { return with_openbd(access, books); });
	if (!filled.error) return std::move(filled.items);
	checked.errors.push_back(std::move(*filled.error));
	return books;
}

Checked check_target(db::SharedDatabase& database, const WatchTarget& target, const Access& access, const Config& config, const std::set<std::string>& owned, std::int64_t now_ms) {
	Checked checked;
	try {
		const std::vector<Candidate> books = only_new(find_candidates(target, access, config, now_ms, checked), target, config, owned, now_ms);
		database.with([&](db::Database& db) {
			for (const Candidate& book : books) {
				if (std::optional<Json> saved = record_release(db, target, book, now_ms)) checked.found.push_back(std::move(*saved));
			}
		});
	} catch (const std::exception& error) {
		checked.errors.emplace_back(error.what());
	}
	for (std::string& error : checked.errors) error = std::string(name_of(target.kind)) + " target — " + error;
	return checked;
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

Json check_new_releases(db::SharedDatabase& database, const Access& given, const Config& config, std::int64_t now_ms, std::size_t at_once, chains::Step& step) {
	const Access access{ given.env, step.stop(), given.log };
	const auto [targets, owned] = database.with([&](db::Database& db) { return std::pair(watch_targets(db, config), owned_title_keys(db)); });
	std::vector<Checked> checked(targets.size());
	const auto check_batch = [&, &targets = targets, &owned = owned](std::size_t first, chains::Step& unit) {
		const std::size_t end = std::min(first + kBatch, targets.size());
		Json errors = Json::array();
		std::size_t found = 0;
		std::size_t silent = 0;
		for (std::size_t i = first; i < end; ++i) {
			if (runtime::is_stopped(access.stop)) throw runtime::Stopped{};
			checked[i] = check_target(database, targets[i], access, config, owned, now_ms);
			for (const std::string& error : checked[i].errors) errors.push_back(error);
			found += checked[i].found.size();
			if (!checked[i].is_answered) ++silent;
		}
		if (silent == end - first) throw chains::Failure("source-unavailable", true, "どの相手も答えませんでした");
		unit.result(Json::object({ { "checked", end - first }, { "found", found }, { "errors", std::move(errors) } }));
	};
	const std::size_t batches = (targets.size() + kBatch - 1) / kBatch;
	for (std::size_t i = 0; i < batches; ++i) step.plan(batch_part(i));
	chains::side_by_side(batches, at_once, [&](std::size_t i) { (void)step.attempt(batch_part(i), [&](chains::Step& unit) { check_batch(i * kBatch, unit); }); });

	Json found = Json::array();
	Json errors = Json::array();
	for (Checked& one : checked) {
		for (Json& release : one.found) found.push_back(std::move(release));
		for (std::string& error : one.errors) errors.push_back(std::move(error));
	}
	return Json::object({ { "checkedTargets", targets.size() }, { "found", std::move(found) }, { "errors", std::move(errors) }, { "ranAt", portus::iso_time(now_ms) } });
}

}
