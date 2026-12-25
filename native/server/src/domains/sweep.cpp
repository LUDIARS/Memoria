// Domain: browsing-history
#include "domains/sweep.hpp"

#include <algorithm>
#include <atomic>
#include <unordered_set>

#include "chains/side_by_side.hpp"
#include "domains/store.hpp"
#include "net/browser_page.hpp"

namespace memoria::server::domains {

using portus::Json;

namespace {

constexpr std::size_t kMostAtOnce = 200;
constexpr std::size_t kBatch = 10;
constexpr std::size_t kBatchesAtOnce = 2;		//いくつものサイトと LLM に、1 度に聞く数

const chains::Part kScan{ .name = "scan", .failure = "storage-failed" };
const chains::Part kSites{ .name = "sites", .after = "scan", .effect = portus::UnitEffect::committed };

chains::Part batch_part(std::size_t index) {
	return { .name = "site-batch", .key = "b" + std::to_string(index + 1), .is_required = false, .failure = "storage-failed", .effect = portus::UnitEffect::committed };
}

//待ち行列に入っているドメイン
std::unordered_set<std::string> queued_domains(const DomainDeps& deps) {
	std::unordered_set<std::string> names;
	const Json jobs = deps.queue.snapshot();
	for (const Json& job : jobs.at("items").items()) names.insert(job.at("domain").as_string());
	return names;
}

//分類できた数を返す
std::size_t classify_batch(const DomainDeps& deps, const std::vector<std::string>& domains, std::size_t first, chains::Step& unit) {
	const std::size_t end = std::min(first + kBatch, domains.size());
	std::size_t done = 0;
	for (std::size_t i = first; i < end; ++i) {
		if (runtime::is_stopped(unit.stop())) throw runtime::Stopped{};
		if (classify_now(deps, domains[i], unit)) ++done;
	}
	unit.result(Json::object({ { "done", done }, { "failed", end - first - done } }));
	return done;
}

Json sweep(const DomainDeps& deps, bool force, chains::Step& step) {
	step.plan(kScan);
	step.plan(kSites);
	Json counts;
	const std::vector<std::string> domains = step.run(kScan, [&](chains::Step& unit) {
		VisitedDomains visited = visited_domains(deps, force);
		const std::size_t found = visited.to_classify.size();
		visited.to_classify.resize(std::min(kMostAtOnce, found));
		counts = Json::object({
			{ "scannedUrls", visited.urls }, { "uniqueDomains", visited.unique }, { "skippedExisting", visited.known }, { "skippedHost", visited.own },
			{ "remaining", found - visited.to_classify.size() },
		});
		unit.result(counts);
		return visited.to_classify;
	});
	std::atomic<std::size_t> done = 0;
	step.run(kSites, [&](chains::Step& sites) {
		const std::size_t batches = (domains.size() + kBatch - 1) / kBatch;
		for (std::size_t i = 0; i < batches; ++i) sites.plan(batch_part(i));
		chains::side_by_side(batches, kBatchesAtOnce, [&](std::size_t i) {
			(void)sites.attempt(batch_part(i), [&](chains::Step& unit) { done += classify_batch(deps, domains, i * kBatch, unit); });
		});
	});
	counts.set("done", done.load());
	counts.set("failed", domains.size() - done);
	return counts;
}

}

VisitedDomains visited_domains(const DomainDeps& deps, bool force) {
	const std::vector<std::string> urls = deps.database.with(list_visited_urls);
	const std::unordered_set<std::string> waiting = queued_domains(deps);
	std::unordered_set<std::string> seen;
	VisitedDomains out;
	out.urls = urls.size();
	for (const std::string& url : urls) {
		const std::string domain = domain_of(url);
		if (domain.empty() || !seen.insert(domain).second) continue;
		if (net::is_own_host(domain)) {
			++out.own;
			continue;
		}
		const Json row = deps.database.with([&](db::Database& db) { return find(db, domain); });
		const bool is_left = row.at("status") == Json("pending") && !waiting.contains(domain);
		if (row.is_null() || force || is_left) out.to_classify.push_back(domain);
		else ++out.known;
	}
	out.unique = seen.size();
	return out;
}

void start_sweep(const DomainDeps& deps, bool force, const chains::WorkPtr& work) {
	deps.chains.run_in_background(work, [deps, force](chains::Step& step) { return sweep(deps, force, step); });
}

}
