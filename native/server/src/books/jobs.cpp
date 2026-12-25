// Domain: books
#include "books/jobs.hpp"

#include <portus/util.hpp>

#include "books/enrich.hpp"
#include "books/new_releases.hpp"
#include "books/shelf.hpp"
#include "books/suggest.hpp"
#include "chains/number_text.hpp"
#include "js/coerce.hpp"

namespace memoria::server::books {

using portus::Json;

namespace {

//相手を叩き続けないための、同時に進める束の数
constexpr std::size_t kBackfillAtOnce = 4;
constexpr std::size_t kReleasesAtOnce = 3;
constexpr std::size_t kVerifyAtOnce = 3;

const chains::Part kReleases{ .name = "releases", .failure = "sources-failed", .effect = portus::UnitEffect::committed };
const chains::Part kSuggestions{ .name = "suggestions", .failure = "sources-failed", .after = "releases", .effect = portus::UnitEffect::committed };

void fail_on_errors(const char* what, const Json& errors) {
	if (errors.items().empty()) return;
	std::string reasons;
	for (const Json& error : errors.items()) reasons += (reasons.empty() ? "" : "; ") + error.as_string();
	throw chains::Failure("sources-failed", true, std::string(what) + " sources failed: " + reasons, portus::UnitEffect::partial);
}

Json carried(const Json& data) {
	return chains::numbers_as_text(data, { "rating", "score" });
}

}

Json lookup_view(const Lookup& found, const std::string& title) {
	Json candidates = Json::array();
	for (const Candidate& book : found.candidates) candidates.push_back(to_json(book));
	const std::optional<Candidate> match = best_match(found.candidates, title);
	return Json::object({ { "candidates", std::move(candidates) }, { "warning", json_or_null(found.warning) }, { "match", match ? to_json(*match) : Json() } });
}

//---- 重なってもよい仕事

Lookup Jobs::look_up(const std::string& title, const std::string& author) {
	Lookup found;
	(void)deps_.chains.run_here(kLookupLane, "", [&](chains::Step& step) {
		found = books::look_up(lookup(), config(), title, author, step);
		return carried(lookup_view(found, title));
	});
	return found;
}

void Jobs::start_lookup(const std::string& title, const std::string& author, const chains::WorkPtr& work) {
	deps_.chains.run_in_background(work, [this, title, author](chains::Step& step) { return carried(lookup_view(books::look_up(lookup(), config(), title, author, step), title)); });
}

Json Jobs::fill(double id, chains::Step& step) const {
	Json result = enrich_book(deps_.database, lookup(), config(), id, step).value_or(Json());
	if (result.is_null()) throw chains::Failure("book-missing", false, "book not found");
	const std::optional<Book> book = deps_.database.with([&](db::Database& db) { return find(db, id); });
	return Json::object({ { "result", std::move(result) }, { "book", book ? to_json(*book) : Json() } });
}

std::optional<Json> Jobs::enrich(double id) {
	try {
		return deps_.chains.run_here(kFillLane, js::to_string(Json(id)), [&](chains::Step& step) { return fill(id, step); });
	} catch (const chains::Failure& failure) {
		if (failure.problem().kind == "book-missing") return std::nullopt;
		throw;
	}
}

void Jobs::start_enrich(double id, const chains::WorkPtr& work) {
	deps_.chains.run_in_background(work, [this, id](chains::Step& step) { return carried(fill(id, step)); });
}

//---- 重ねて動かさない仕事

std::optional<Json> Jobs::run_alone(SingleFlight& flight, const char* lane, const char* target, const Body& body) {
	return flight.run_if_idle([&] {
		Json data;
		(void)deps_.chains.run_here(lane, target, [&](chains::Step& step) {
			data = body(1, step);
			return Json::object({ { "result", carried(data) } });
		});
		return data;
	});
}

void Jobs::start_alone(SingleFlight& flight, std::size_t at_once, const Body& body, const chains::WorkPtr& work) {
	deps_.chains.run_in_background(work, [&flight, at_once, body](chains::Step& step) {
		return Json::object({ { "result", carried(flight.run_or_join([&] { return body(at_once, step); })) } });
	});
}

Json Jobs::find_releases(std::int64_t now_ms, std::size_t at_once, chains::Step& step) const {
	return check_new_releases(deps_.database, deps_.access, config(), now_ms, at_once, step);
}

Json Jobs::suggest(std::int64_t now_ms, std::size_t at_once, chains::Step& step) const {
	return make_suggestions(deps_.database, lookup(), now_ms, at_once, step);
}

Json Jobs::go_round(std::int64_t now_ms, std::size_t at_once, chains::Step& step) {
	step.plan(kReleases);
	step.plan(kSuggestions);
	const auto report = [](chains::Step& unit, const char* name, std::size_t count, const Json& errors) { unit.result(Json::object({ { name, count }, { "errors", errors } })); };
	Json releases = step.run(kReleases, [&](chains::Step& unit) {
		Json out = find_releases(now_ms, at_once, unit);
		report(unit, "found", out.at("found").items().size(), out.at("errors"));
		fail_on_errors("new-release", out.at("errors"));
		return out;
	});
	const std::size_t suggestions = step.run(kSuggestions, [&](chains::Step& unit) {
		const Json out = suggesting_.run_or_join([&] { return suggest(now_ms, at_once, unit); });
		const std::size_t count = out.at("suggestions").items().size();
		report(unit, "suggestions", count, out.at("errors"));
		fail_on_errors("suggestion", out.at("errors"));
		return count;
	});
	return Json::object({ { "newReleases", std::move(releases) }, { "suggestionCount", suggestions } });
}

std::optional<Json> Jobs::enrich_missing() {
	return run_alone(enriching_, kBackfillLane, kOnlyTarget, [this](std::size_t at_once, chains::Step& step) { return enrich_missing_books(deps_.database, lookup(), config(), at_once, step); });
}

std::optional<Json> Jobs::check_releases() {
	return run_alone(finding_releases_, kReleasesLane, kOnlyTarget, [this](std::size_t at_once, chains::Step& step) { return find_releases(portus::now_ms(), at_once, step); });
}

std::optional<Json> Jobs::refresh_suggestions() {
	return run_alone(suggesting_, kSuggestionsLane, kOnlyTarget, [this](std::size_t at_once, chains::Step& step) { return suggest(portus::now_ms(), at_once, step); });
}

std::optional<Json> Jobs::run_weekly(std::int64_t now_ms) {
	return run_alone(finding_releases_, kReleasesLane, kWeeklyTarget, [this, now_ms](std::size_t at_once, chains::Step& step) { return go_round(now_ms, at_once, step); });
}

void Jobs::start_enrich_missing(const chains::WorkPtr& work) {
	start_alone(enriching_, kBackfillAtOnce, [this](std::size_t at_once, chains::Step& step) { return enrich_missing_books(deps_.database, lookup(), config(), at_once, step); }, work);
}

void Jobs::start_releases(const chains::WorkPtr& work) {
	start_alone(finding_releases_, kReleasesAtOnce, [this](std::size_t at_once, chains::Step& step) { return find_releases(portus::now_ms(), at_once, step); }, work);
}

void Jobs::start_suggestions(const chains::WorkPtr& work) {
	start_alone(suggesting_, kVerifyAtOnce, [this](std::size_t at_once, chains::Step& step) { return suggest(portus::now_ms(), at_once, step); }, work);
}

void Jobs::start_weekly(const chains::WorkPtr& work) {
	start_alone(finding_releases_, kReleasesAtOnce, [this](std::size_t at_once, chains::Step& step) { return go_round(portus::now_ms(), at_once, step); }, work);
}

}
