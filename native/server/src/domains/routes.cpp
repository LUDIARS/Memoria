// Domain: browsing-history
#include "domains/routes.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "domains/store.hpp"
#include "domains/sweep.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "net/browser_page.hpp"

namespace memoria::server::domains {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

//1 つずつ動かし、待ちは 7 つまで
chains::Operation classification_operation(std::uint16_t number, const char* root) {
	return { .number = number, .root = root, .timeout_ms = 620'000, .lane = kDomainLane, .max_running = 8, .is_durable = true };
}

const chains::Operation kSweep{ .number = 0x1036, .root = "domain-sweep", .timeout_ms = 7'600'000, .lane = kSweepLane, .is_durable = true };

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

//本文の url が指すドメイン。断るときは chains::Refusal
std::string wanted_domain(const Json& body) {
	const std::string url = js::trimmed(body.at("url"));
	if (url.empty()) throw chains::invalid_argument("url required");
	const std::string lower = portus::to_lower(url);
	std::string domain;
	if (portus::starts_with(lower, "http://") || portus::starts_with(lower, "https://")) {
		domain = domain_of(url);
		if (domain.empty()) throw chains::invalid_argument("invalid url: Invalid URL");
	} else if (starts_with_host_name(url)) {
		domain = lower.substr(0, lower.find('/'));
	} else {
		throw chains::invalid_argument("url or hostname required");
	}
	if (net::is_own_host(domain)) throw chains::invalid_argument("localhost / loopback はスキップされます");
	return domain;
}

std::string classifiable_param(const RequestContext& ctx) {
	std::string domain = domain_param(ctx);
	if (net::is_own_host(domain)) throw chains::invalid_argument("skipped domain");
	return domain;
}

chains::Order classification(const DomainDeps& deps, const std::string& domain) {
	return { domain, [deps, domain](const chains::WorkPtr& work) { enqueue_domain(deps, domain, work); } };
}

Reply add_from_url(const DomainDeps& deps, const RequestContext& ctx) {
	try {
		const std::string domain = wanted_domain(http::read_json_object(ctx));
		const bool is_known = !deps.database.with([&](db::Database& db) { return find(db, domain); }).is_null();
		enqueue_domain(deps, domain);
		return http::json_reply(Json::object({ { "domain", domain }, { "queued", true }, { "duplicate", is_known } }), 201);
	} catch (const chains::Refusal& refusal) {
		return http::error_reply(refusal.what(), refusal.status());
	}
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
	try {
		enqueue_domain(deps, classifiable_param(ctx));
		return http::json_reply(Json::object({ { "queued", true } }));
	} catch (const chains::Refusal& refusal) {
		return http::error_reply(refusal.what(), refusal.status());
	}
}

Reply erase(const DomainDeps& deps, const RequestContext& ctx) {
	deps.database.with([&](db::Database& db) { remove(db, domain_param(ctx)); });
	return http::json_reply(Json::object({ { "ok", true } }));
}

Reply classify_visited(const DomainDeps& deps, const RequestContext& ctx) {
	const bool force = http::read_json_object(ctx).at("force").as_bool();
	const VisitedDomains visited = visited_domains(deps, force);
	for (const std::string& domain : visited.to_classify) enqueue_visited_domain(deps, domain);
	return http::json_reply(Json::object({
		{ "scanned_urls", visited.urls }, { "unique_domains", visited.unique }, { "queued", visited.to_classify.size() }, { "skipped_existing", visited.known },
		{ "skipped_host", visited.own }, { "queue_depth", deps.queue.status().depth }, { "force", force },
	}));
}

}

http::Routes routes(const DomainDeps& deps) {
	const auto route = [&](const char* method, const char* path, Reply (*handler)(const DomainDeps&, const RequestContext&)) {
		return portus::RouteDef(method, path, [deps, handler](RequestContext& ctx) { return handler(deps, ctx); });
	};
	return {
		chains::with_chain(route("POST", "/api/domains/from-url", add_from_url), classification_operation(0x1034, "domain-add"),
			[deps](const RequestContext&, const Json& params) { return classification(deps, wanted_domain(params)); }, deps.chains),
		route("GET", "/api/domains", list),
		route("GET", "/api/domains/{domain}", show),
		route("PATCH", "/api/domains/{domain}", edit),
		chains::with_chain(route("POST", "/api/domains/{domain}/regenerate", classify_again), classification_operation(0x1035, "domain-classify"),
			[deps](const RequestContext& ctx, const Json&) { return classification(deps, classifiable_param(ctx)); }, deps.chains),
		route("DELETE", "/api/domains/{domain}", erase),
		chains::with_chain(route("POST", "/api/domains/recatalog-all", classify_visited), kSweep, [deps](const RequestContext&, const Json& params) {
			return chains::Order{ kSweepTarget, [deps, force = params.at("force").as_bool()](const chains::WorkPtr& work) { start_sweep(deps, force, work); } };
		}, deps.chains),
	};
}

}
