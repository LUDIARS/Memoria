// Domain: browsing-history
#include "browsing/suggestions.hpp"

#include <algorithm>
#include <optional>
#include <set>
#include <unordered_map>
#include <utility>

#include "browsing/page_address.hpp"

namespace memoria::server::browsing {

using portus::Json;

namespace {

constexpr double kSameDomainPoints = 10;
constexpr double kSamePlacePoints = 8;
constexpr double kPointsPerVisit = 2;
constexpr double kMaxCountedVisits = 20;

struct SavedSite {
	double pages = 0;
	std::set<std::string> first_segments;
};

using SavedSites = std::unordered_map<std::string, SavedSite>;

SavedSites saved_sites(const std::vector<std::string>& urls) {
	SavedSites sites;
	for (const std::string& url : urls) {
		const std::optional<std::string> host = host_of(url);
		if (!host || host->empty()) continue;
		SavedSite& site = sites[*host];
		site.pages += 1;
		if (std::string segment = first_path_segment(url); !segment.empty()) site.first_segments.insert(std::move(segment));
	}
	return sites;
}

struct Suggestion {
	Json row;
	double score = 0;
	std::string last_seen_at;
	std::size_t position = 0;
};

Suggestion score(const Json& visit, std::size_t position, const SavedSites& sites) {
	const std::string& url = visit.at("url").as_string();
	const std::optional<std::string> host = host_of(url);
	const auto site = sites.find(host.value_or(""));
	const double same_domain = site == sites.end() ? 0 : site->second.pages;
	const bool same_place = site != sites.end() && site->second.first_segments.contains(first_path_segment(url));
	const double visits = visit.at("visit_count").as_number();
	const double points = same_domain * kSameDomainPoints + (same_place ? kSamePlacePoints : 0) + std::min(visits == 0 ? 1 : visits, kMaxCountedVisits) * kPointsPerVisit;

	Json row = visit;
	row.set("domain", host ? Json(*host) : Json());
	row.set("same_domain_bookmarks", same_domain);
	row.set("same_path_prefix_bookmarks", same_place ? 1 : 0);
	row.set("score", points);
	return { std::move(row), points, visit.at("last_seen_at").as_string(), position };
}

}

Json rank_suggestions(const Json& visits, const std::vector<std::string>& bookmarked_urls) {
	const SavedSites sites = saved_sites(bookmarked_urls);
	std::vector<Suggestion> found;
	found.reserve(visits.items().size());
	for (const Json& visit : visits.items()) found.push_back(score(visit, found.size(), sites));
	//点も時刻も同じなら、Node 版の比べ方では元の並びと逆になる
	std::ranges::sort(found, [](const Suggestion& a, const Suggestion& b) {
		if (a.score != b.score) return a.score > b.score;
		if (a.last_seen_at != b.last_seen_at) return a.last_seen_at > b.last_seen_at;
		return a.position > b.position;
	});
	Json out = Json::array();
	for (Suggestion& suggestion : found) out.push_back(std::move(suggestion.row));
	return out;
}

}
