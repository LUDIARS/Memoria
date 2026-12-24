// Domain: books
#include "books/jobs.hpp"

#include <stdexcept>

#include <portus/util.hpp>

#include "books/book_settings.hpp"
#include "books/enrich.hpp"
#include "books/new_releases.hpp"
#include "books/suggest.hpp"

namespace memoria::server::books {

using portus::Json;

namespace {

void fail_on_errors(const char* what, const Json& errors) {
	if (errors.items().empty()) return;
	std::string reasons;
	for (const Json& error : errors.items()) reasons += (reasons.empty() ? "" : "; ") + error.as_string();
	throw std::runtime_error(std::string(what) + " sources failed: " + reasons);
}

}

std::optional<Json> Jobs::enrich_missing() {
	return enriching_.run_if_idle([this] { return enrich_missing_books(deps_.database, lookup(), deps_.database.with(load_config)); });
}

std::optional<Json> Jobs::check_releases() {
	return finding_releases_.run_if_idle([this] { return check_new_releases(deps_.database, deps_.access, deps_.database.with(load_config), portus::now_ms()); });
}

std::optional<Json> Jobs::refresh_suggestions() {
	return suggesting_.run_if_idle([this] { return make_suggestions(deps_.database, lookup(), portus::now_ms()); });
}

std::optional<Json> Jobs::run_weekly(std::int64_t now_ms) {
	return finding_releases_.run_if_idle([this, now_ms] {
		Json releases = check_new_releases(deps_.database, deps_.access, deps_.database.with(load_config), now_ms);
		fail_on_errors("new-release", releases.at("errors"));
		const Json suggested = suggesting_.run_or_join([this, now_ms] { return make_suggestions(deps_.database, lookup(), now_ms); });
		fail_on_errors("suggestion", suggested.at("errors"));
		return Json::object({ { "newReleases", std::move(releases) }, { "suggestionCount", suggested.at("suggestions").items().size() } });
	});
}

}
