// Domain: memo-and-diary
#include "diary/visit_summary.hpp"

#include <algorithm>
#include <array>
#include <functional>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "browsing/page_address.hpp"
#include "db/json_row.hpp"
#include "diary/stored_time.hpp"
#include "diary/values.hpp"

namespace memoria::server::diary {

using portus::Json;

namespace {

constexpr std::size_t kHours = 24;
constexpr std::size_t kTopDomains = 20;

struct DomainHits {
	std::string domain;
	double count = 0;
	std::array<bool, kHours> hours{};
};

class Counter {
public:
	void add(const std::string& domain, const std::string& time) {
		//読めない時刻は 0 時に数える (Node 版と同じ)
		const auto hour = static_cast<std::size_t>(local_hour(time).value_or(0));
		hourly_[hour] += 1;
		if (first_.empty() || time < first_) first_ = time;
		if (last_.empty() || time > last_) last_ = time;
		if (domain.empty()) return;
		const auto [found, added] = positions_.try_emplace(domain, domains_.size());
		if (added) domains_.push_back({ .domain = domain });
		DomainHits& hits = domains_[found->second];
		hits.count += 1;
		hits.hours[hour] = true;
	}

	//多い順。同じ数なら、先に出てきたものが上
	[[nodiscard]] std::vector<DomainHits> top() const {
		std::vector<DomainHits> sorted = domains_;
		std::ranges::stable_sort(sorted, std::greater<>(), &DomainHits::count);
		if (sorted.size() > kTopDomains) sorted.resize(kTopDomains);
		return sorted;
	}

	[[nodiscard]] const std::array<double, kHours>& hourly() const { return hourly_; }
	[[nodiscard]] std::size_t unique_domains() const { return domains_.size(); }
	[[nodiscard]] const std::string& first() const { return first_; }
	[[nodiscard]] const std::string& last() const { return last_; }

private:
	std::array<double, kHours> hourly_{};
	std::vector<DomainHits> domains_;
	std::unordered_map<std::string, std::size_t> positions_;
	std::string first_;
	std::string last_;
};

Json set_hours(const std::array<bool, kHours>& hours) {
	Json out = Json::array();
	for (std::size_t hour = 0; hour < kHours; ++hour) {
		if (hours[hour]) out.push_back(hour);
	}
	return out;
}

//辞書で「見せない」と決めたドメインは出さない
Json describe_domains(db::Database& db, const std::vector<DomainHits>& top) {
	Json out = Json::array();
	for (const DomainHits& hits : top) {
		const Json site = db::select_one(db, "SELECT site_name, description, can_do, kind, title, domain_private FROM domain_catalog WHERE domain = ?", { hits.domain });
		Json view = Json::object({ { "domain", hits.domain }, { "count", hits.count }, { "active_hours", set_hours(hits.hours) } });
		if (!site.is_null()) {
			if (js::truthy(site.at("domain_private"))) continue;
			view.set("site_name", or_null(site.at("site_name")));
			view.set("description", or_null(site.at("description")));
			view.set("can_do", or_null(site.at("can_do")));
			view.set("kind", or_null(site.at("kind")));
			view.set("catalog_title", or_null(site.at("title")));
			view.set("domain_private", false);
		}
		out.push_back(std::move(view));
	}
	return out;
}

}

VisitSummary summarize_visits(db::Database& db, const std::string& date) {
	Counter counter;
	VisitSummary summary;
	db.prepare(R"sql(
		SELECT domain, visited_at
		FROM visit_events
		WHERE date(visited_at, 'localtime') = ?
		ORDER BY visited_at ASC)sql")
		.bind_all(date).for_each([&](const auto& row) {
			counter.add(row.column_is_null(0) ? "" : row.column_text(0), row.column_text(1));
			++summary.events;
		});
	db.prepare(R"sql(
		SELECT v.url, v.last_seen_at
		FROM page_visits v
		WHERE date(v.last_seen_at, 'localtime') = ?)sql")
		.bind_all(date).for_each([&](const auto& row) {
			const std::optional<std::string> host = browsing::host_of(row.column_text(0));
			if (!host || host->empty()) return;
			counter.add(*host, row.column_text(1));
			++summary.pages;
		});

	summary.unique_domains = counter.unique_domains();
	summary.top_domains = describe_domains(db, counter.top());
	summary.hourly = Json::array();
	std::array<bool, kHours> active{};
	for (std::size_t hour = 0; hour < kHours; ++hour) {
		const double count = counter.hourly()[hour];
		summary.total += count;
		active[hour] = count > 0;
		summary.hourly.push_back(count);
	}
	summary.active_hours = set_hours(active);
	summary.first_at = or_null(counter.first());
	summary.last_at = or_null(counter.last());
	return summary;
}

}
