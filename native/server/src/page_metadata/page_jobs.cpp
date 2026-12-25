// Domain: feed-ingestion
#include "page_metadata/page_jobs.hpp"

#include <optional>
#include <vector>

#include "net/browser_page.hpp"
#include "net/web_url.hpp"
#include "page_metadata/describe_page.hpp"
#include "page_metadata/store.hpp"

namespace memoria::server::page_metadata {

using portus::Json;

namespace {

constexpr int kMaxResumed = 20;		//起動のたびに LLM を呼びすぎないため。残りは次の起動が拾う

void collect(const PageDeps& deps, const std::string& url) {
	const Description found = describe_page(url, deps.llm, deps.cancel);
	deps.database.with([&](db::Database& db) {
		if (found.is_gone) remove(db, url);
		else update(db, url, found.patch);
	});
	if (found.is_gone) deps.log.info("[page-meta] dropped " + url + ": " + found.patch.error.value_or(""));
}

void enqueue(const PageDeps& deps, const std::string& url) {
	deps.queue.enqueue(Json::object({ { "kind", "page" }, { "url", url }, { "title", url } }), [deps, url] { collect(deps, url); });
}

}

void enqueue_new_page(const PageDeps& deps, const std::string& url) {
	const std::optional<net::WebUrl> parsed = net::parse_web_url(url);
	if (!parsed || net::is_own_host(parsed->hostname)) return;
	const bool is_new = deps.database.with([&](db::Database& db) { return insert_pending(db, url); });
	if (is_new) enqueue(deps, url);
}

std::size_t enqueue_pending_pages(const PageDeps& deps) {
	const std::vector<std::string> urls = deps.database.with([](db::Database& db) { return list_pending(db, kMaxResumed); });
	for (const std::string& url : urls) enqueue(deps, url);
	return urls.size();
}

}
