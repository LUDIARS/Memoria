// Domain: browsing-history
#include "domains/domain_jobs.hpp"

#include <optional>

#include <portus/util.hpp>

#include "domains/classify.hpp"
#include "domains/store.hpp"
#include "net/browser_page.hpp"
#include "net/web_url.hpp"

namespace memoria::server::domains {

using portus::Json;

namespace {

Json job_meta(const std::string& domain) {
	return Json::object({ { "kind", "domain" }, { "domain", domain }, { "title", domain } });
}

void save(const DomainDeps& deps, const std::string& domain, const Patch& patch) {
	deps.database.with([&](db::Database& db) { update(db, domain, patch); });
}

}

std::string domain_of(std::string_view url) {
	const std::optional<net::WebUrl> parsed = net::parse_web_url(url);
	return parsed ? portus::to_lower(parsed->hostname) : "";
}

void enqueue_new_domain(const DomainDeps& deps, const std::string& url) {
	const std::string domain = domain_of(url);
	if (net::is_own_host(domain)) return;
	const bool is_new = deps.database.with([&](db::Database& db) { return insert_pending(db, domain); });
	if (is_new) deps.queue.enqueue(job_meta(domain), [deps, domain] { save(deps, domain, classify(domain, deps.llm, deps.cancel)); });
}

void enqueue_again(const DomainDeps& deps, const std::string& domain) {
	deps.database.with([&](db::Database& db) { insert_pending(db, domain); });
	deps.queue.enqueue(job_meta(domain), [deps, domain] {
		Patch patch = classify(domain, deps.llm, deps.cancel);
		if (patch.error) {
			//前の分類がある行を、途中までの結果で上書きしない
			patch.title.reset();
			patch.description.reset();
		}
		save(deps, domain, patch);
	});
}

}
