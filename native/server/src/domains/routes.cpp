// Domain: browsing-history
#include "domains/routes.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "domains/store.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "net/browser_page.hpp"

namespace memoria::server::domains {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

bool is_ascii_letter(char c) {
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool is_host_char(char c) {
	return is_ascii_letter(c) || (c >= '0' && c <= '9') || c == '.' || c == '-';
}

//"example.com" や "example.com/path" のように、名前から始まるか (頭に 1 文字以上、点、英字 2 文字以上)
bool starts_with_host_name(std::string_view text) {
	const std::string_view name = text.substr(0, static_cast<std::size_t>(std::ranges::find_if_not(text, is_host_char) - text.begin()));
	for (std::size_t dot = name.find('.', 1); dot != std::string_view::npos; dot = name.find('.', dot + 1)) {
		if (dot + 2 < name.size() && is_ascii_letter(name[dot + 1]) && is_ascii_letter(name[dot + 2])) return true;
	}
	return false;
}

std::string domain_param(const RequestContext& ctx) {
	return portus::to_lower(http::text_param(ctx, "domain"));
}

Reply add_from_url(const DomainDeps& deps, const RequestContext& ctx) {
	const std::string url = js::trimmed(http::read_json_object(ctx).at("url"));
	if (url.empty()) return http::error_reply("url required", 400);
	const std::string lower = portus::to_lower(url);
	std::string domain;
	if (portus::starts_with(lower, "http://") || portus::starts_with(lower, "https://")) {
		domain = domain_of(url);
		if (domain.empty()) return http::error_reply("invalid url: Invalid URL", 400);
	} else if (starts_with_host_name(url)) {
		domain = lower.substr(0, lower.find('/'));
	} else {
		return http::error_reply("url or hostname required", 400);
	}
	if (net::is_own_host(domain)) return http::error_reply("localhost / loopback はスキップされます", 400);
	const bool is_known = !deps.database.with([&](db::Database& db) { return find(db, domain); }).is_null();
	enqueue_again(deps, domain);
	return http::json_reply(Json::object({ { "domain", domain }, { "queued", true }, { "duplicate", is_known } }), 201);
}

Reply list(const DomainDeps& deps, const RequestContext& ctx) {
	std::optional<std::string> search = ctx.query_first("q");
	if (search) search = std::string(portus::ecma_trim(*search));
	if (search && search->empty()) search.reset();
	return http::json_reply(Json::object({ { "items", deps.database.with([&](db::Database& db) { return list_with_visits(db, search); }) } }));
}

Reply show(const DomainDeps& deps, const RequestContext& ctx) {
	const Json row = deps.database.with([&](db::Database& db) { return find(db, domain_param(ctx)); });
	return row.is_null() ? http::error_reply("not found", 404) : http::json_reply(row);
}

Reply edit(const DomainDeps& deps, const RequestContext& ctx) {
	const std::string domain = domain_param(ctx);
	return deps.database.with([&](db::Database& db) {
		if (find(db, domain).is_null()) return http::error_reply("not found", 404);
		update_by_user(db, domain, http::read_json_object(ctx));
		return http::json_reply(find(db, domain));
	});
}

Reply classify_again(const DomainDeps& deps, const RequestContext& ctx) {
	const std::string domain = domain_param(ctx);
	if (net::is_own_host(domain)) return http::error_reply("skipped domain", 400);
	enqueue_again(deps, domain);
	return http::json_reply(Json::object({ { "queued", true } }));
}

Reply erase(const DomainDeps& deps, const RequestContext& ctx) {
	deps.database.with([&](db::Database& db) { remove(db, domain_param(ctx)); });
	return http::json_reply(Json::object({ { "ok", true } }));
}

//待ち行列に入っているドメイン
std::unordered_set<std::string> queued_domains(const DomainDeps& deps) {
	std::unordered_set<std::string> names;
	const Json jobs = deps.queue.snapshot();
	for (const Json& job : jobs.at("items").items()) names.insert(job.at("domain").as_string());
	return names;
}

//閲覧の記録にあるドメインを、まとめて分類に回す。分類待ちのまま残ったものも拾う。force なら、もう分類したものもやり直す
Reply classify_visited(const DomainDeps& deps, const RequestContext& ctx) {
	const bool force = http::read_json_object(ctx).at("force").as_bool();
	const std::vector<std::string> urls = deps.database.with(list_visited_urls);
	const std::unordered_set<std::string> waiting = queued_domains(deps);
	std::unordered_set<std::string> seen;
	int queued = 0;
	int known = 0;
	int own = 0;
	for (const std::string& url : urls) {
		const std::string domain = domain_of(url);
		if (domain.empty() || !seen.insert(domain).second) continue;
		if (net::is_own_host(domain)) {
			++own;
			continue;
		}
		const Json row = deps.database.with([&](db::Database& db) { return find(db, domain); });
		if (row.is_null()) {
			enqueue_new_domain(deps, url);
			++queued;
		} else if (force || (row.at("status") == Json("pending") && !waiting.contains(domain))) {
			enqueue_again(deps, domain);
			++queued;
		} else {
			++known;
		}
	}
	return http::json_reply(Json::object({
		{ "scanned_urls", urls.size() }, { "unique_domains", seen.size() }, { "queued", queued }, { "skipped_existing", known }, { "skipped_host", own },
		{ "queue_depth", deps.queue.status().depth }, { "force", force },
	}));
}

}

http::Routes routes(const DomainDeps& deps) {
	const auto route = [&](const char* method, const char* path, Reply (*handler)(const DomainDeps&, const RequestContext&)) {
		return portus::RouteDef(method, path, [deps, handler](RequestContext& ctx) { return handler(deps, ctx); });
	};
	return {
		route("POST", "/api/domains/from-url", add_from_url),
		route("GET", "/api/domains", list),
		route("GET", "/api/domains/{domain}", show),
		route("PATCH", "/api/domains/{domain}", edit),
		route("POST", "/api/domains/{domain}/regenerate", classify_again),
		route("DELETE", "/api/domains/{domain}", erase),
		route("POST", "/api/domains/recatalog-all", classify_visited),
	};
}

}
