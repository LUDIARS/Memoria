// Domain: feed-ingestion
#include "page_metadata/page_jobs.hpp"

#include <optional>

#include "net/browser_page.hpp"
#include "net/web_url.hpp"
#include "page_metadata/describe_page.hpp"
#include "page_metadata/store.hpp"

namespace memoria::server::page_metadata {

using portus::Json;

namespace {

void collect(const PageDeps& deps, const std::string& url) {
	const Description found = describe_page(url, deps.llm, deps.cancel);
	deps.database.with([&](db::Database& db) {
		if (found.is_gone) remove(db, url);
		else update(db, url, found.patch);
	});
	if (found.is_gone) deps.log.info("[page-meta] dropped " + url + ": " + found.patch.error.value_or(""));
}

}

void enqueue_new_page(const PageDeps& deps, const std::string& url) {
	const std::optional<net::WebUrl> parsed = net::parse_web_url(url);
	if (!parsed || net::is_own_host(parsed->hostname)) return;
	const bool is_new = deps.database.with([&](db::Database& db) { return insert_pending(db, url); });
	if (is_new) deps.queue.enqueue(Json::object({ { "kind", "page" }, { "url", url }, { "title", url } }), [deps, url] { collect(deps, url); });
}

}
