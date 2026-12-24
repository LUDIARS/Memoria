// Domain: usage-trends
#include "trends/visited_domains.hpp"

#include <optional>

#include "browsing/page_address.hpp"
#include "db/day_window.hpp"
#include "db/json_row.hpp"
#include "trends/tally.hpp"

namespace memoria::server::trends {

using portus::Json;

namespace {

constexpr std::size_t kTopDomains = 12;

struct Domain {
	double visits = 0;
	double urls = 0;
	std::string last_seen_at;
};

}

std::vector<VisitedPage> visited_pages(db::Database& db, double days) {
	std::vector<VisitedPage> pages;
	db.prepare(R"sql(
		SELECT v.url, v.visit_count, v.last_seen_at
		FROM page_visits v
		WHERE v.last_seen_at >= datetime('now', ?))sql")
		.bind_all(db::days_ago(days)).for_each([&](const auto& row) { pages.push_back({ row.column_text(0), row.column_double(1), row.column_text(2) }); });
	return pages;
}

Json visited_domains(const std::vector<VisitedPage>& pages) {
	Tally<Domain> domains;
	for (const VisitedPage& page : pages) {
		const std::optional<std::string> host = browsing::host_of(page.url);
		if (!host || host->empty()) continue;
		Domain& domain = domains[*host];
		domain.visits += page.visits == 0 ? 1 : page.visits;
		domain.urls += 1;
		if (page.last_seen_at > domain.last_seen_at) domain.last_seen_at = page.last_seen_at;
	}
	Json out = Json::array();
	for (const auto& [name, domain] : domains.top(kTopDomains, [](const Domain& a, const Domain& b) {
		return a.visits != b.visits ? a.visits > b.visits : a.urls > b.urls;
	})) {
		out.push_back(Json::object({ { "domain", name }, { "visits", domain.visits }, { "urls", domain.urls }, { "last_seen_at", domain.last_seen_at } }));
	}
	return out;
}

}
