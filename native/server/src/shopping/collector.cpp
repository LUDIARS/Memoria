// Domain: shopping-search
#include "shopping/collector.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>
#include <vector>

#include <portus/util.hpp>

#include "js/local_time.hpp"
#include "js/sort_key.hpp"
#include "shopping/crawl.hpp"
#include "shopping/settings.hpp"

namespace memoria::server::shopping {

using portus::Json;

namespace {

std::size_t max_per_source(const Json& config) {
	return static_cast<std::size_t>(config.at("maxItemsPerSource").as_number());
}

void sort_by_source(std::vector<Offer>& offers) {
	std::ranges::stable_sort(offers, [](const Offer& left, const Offer& right) {
		if (left.source_name == right.source_name) return is_cheaper(left, right);
		return js::sorts_before(left.source_name, right.source_name);
	});
}

}

std::optional<Json> Collector::refresh() {
	return run_alone(std::nullopt, [this] { return make_digest(); });
}

std::optional<Json> Collector::search(const std::string& query) {
	return run_alone(query, [this, &query] { return find_cheapest(query); });
}

std::optional<Json> Collector::run_alone(const std::optional<std::string>& query, const std::function<Json()>& work) {
	std::packaged_task<Json()> task(work);
	std::shared_future<Json> result;
	bool is_shared = false;
	{
		const std::lock_guard lock(mutex_);
		is_shared = running_.has_value();
		if (is_shared && !(query && running_->query == query)) return std::nullopt;
		if (!is_shared) running_ = Running{ query, task.get_future().share() };
		result = running_->result;
	}
	if (!is_shared) {
		task();
		const std::lock_guard lock(mutex_);
		running_.reset();
	}
	return result.get();
}

Json Collector::make_digest() const {
	const std::int64_t now = portus::now_ms();
	const Json config = database_.with(load_config);
	Crawled crawled = crawl_sources(enabled_sources(config), max_per_source(config), std::nullopt, stop_);
	const std::size_t failures = crawled.failures.items().size();
	if (crawled.offers.empty() && failures > 0) throw std::runtime_error("all shopping sources failed (" + std::to_string(failures) + ")");
	sort_by_source(crawled.offers);
	Json digest = Json::object({ { "date", js::local_date(now) }, { "generatedAt", portus::iso_time(now) }, { "items", to_json(crawled.offers) }, { "failures", std::move(crawled.failures) } });
	database_.with([&](db::Database& db) { save_digest(db, digest); });
	return digest;
}

Json Collector::find_cheapest(const std::string& query) const {
	const Json config = database_.with(load_config);
	Crawled crawled = crawl_sources(enabled_sources(config), max_per_source(config), query, stop_);
	std::ranges::stable_sort(crawled.offers, is_cheaper);
	const bool has_winner = !crawled.offers.empty() && crawled.offers.front().total_yen();
	return Json::object({
		{ "query", query }, { "searchedAt", portus::iso_time(portus::now_ms()) }, { "winner", has_winner ? to_json(crawled.offers.front()) : Json() },
		{ "offers", to_json(crawled.offers) }, { "failures", std::move(crawled.failures) },
	});
}

bool should_refresh(const Json& config, const Json& latest, std::int64_t now_ms, std::int64_t last_attempt_ms) {
	constexpr std::int64_t kRetryMs = 30 * 60 * 1000;
	if (!config.at("enabled").as_bool() || enabled_sources(config).empty()) return false;
	if (js::local_time(now_ms).hour < config.at("refreshHour").as_number()) return false;
	if (latest.at("date") == Json(js::local_date(now_ms))) return false;
	return now_ms - last_attempt_ms >= kRetryMs;
}

}
