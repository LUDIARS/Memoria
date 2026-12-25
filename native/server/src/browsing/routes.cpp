// Domain: browsing-history
#include "browsing/routes.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <portus/util.hpp>

#include "browsing/day.hpp"
#include "browsing/known_facts.hpp"
#include "browsing/page_address.hpp"
#include "browsing/suggestions.hpp"
#include "browsing/visits.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "js/local_time.hpp"
#include "settings/privacy.hpp"

namespace memoria::server::browsing {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr double kDefaultSuggestionDays = 30;
constexpr std::size_t kMaxSavedUrls = 50;		//1 件ずつ取りに行くので、多いほど長く待たせる
constexpr std::int64_t kActiveMs = 5 * 60'000;				//この間に知らせがあれば、拡張はいま動いている
constexpr std::int64_t kConfiguredMs = 24 * 60 * 60'000;	//この間に知らせがあれば、拡張は入っている

using Deps = std::shared_ptr<const RouteDeps>;

Reply extension_status(const Deps& deps, const RequestContext&) {
	const std::optional<std::string> last = deps->database.with(last_event_time);
	const std::optional<std::int64_t> last_ms = last ? js::parse_utc(*last) : std::nullopt;
	if (!last_ms) return http::json_reply(Json::object({ { "configured", false }, { "last_seen", Json() }, { "active", false } }));
	const std::int64_t age = portus::now_ms() - *last_ms;
	return http::json_reply(Json::object({
		{ "configured", age < kConfiguredMs }, { "active", age < kActiveMs }, { "last_seen", portus::iso_time(*last_ms) }, { "age_ms", age },
	}));
}

//ブラウザの拡張が、タブを開くたびに知らせてくる
Reply record_access(const Deps& deps, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const std::optional<std::string> url = js::string_only(body.at("url"));
	if (!url) return http::error_reply("url required", 400);
	if (!portus::starts_with(*url, "http://") && !portus::starts_with(*url, "https://")) {
		return http::json_reply(Json::object({ { "matched", false }, { "ignored", true } }));
	}
	const bool classify = deps->database.with([&](db::Database& db) {
		record(db, *url, js::string_only(body.at("title")));
		return settings::feature_enabled(settings::load(db), "domain_catalog_auto_classify");
	});
	if (classify) deps->look_up_domain(*url);
	const std::optional<std::int64_t> bookmark = deps->database.with([&](db::Database& db) { return deps->open_bookmark(db, *url); });
	if (!bookmark) return http::json_reply(Json::object({ { "matched", false } }));
	return http::json_reply(Json::object({ { "matched", true }, { "id", *bookmark } }));
}

std::vector<std::optional<std::string>> hosts_of(const Json& visits) {
	std::vector<std::optional<std::string>> hosts;
	for (const Json& visit : visits.items()) hosts.push_back(host_of(visit.at("url").as_string()));
	return hosts;
}

void append_known(std::vector<std::string>& names, const std::vector<std::optional<std::string>>& hosts) {
	for (const std::optional<std::string>& host : hosts) {
		if (host && !host->empty()) names.push_back(*host);
	}
}

Json page_view(const Json* page, const std::optional<std::string>& host) {
	if (!page) return Json::object({ { "status", host && is_this_machine(*host) ? "skipped" : "pending" } });
	return pick(page, {
		{ "status", "status" }, { "summary", "summary" }, { "kind", "kind" }, { "meta_description", "meta_description" },
		{ "og_description", "og_description" }, { "page_title", "title" },
	});
}

Reply list_unsaved(const Deps& deps, const RequestContext& ctx) {
	const std::optional<std::string> since = http::text_query(ctx, "since");
	Json visits;
	std::vector<std::optional<std::string>> hosts;
	std::vector<std::string> urls;
	Facts known_sites;
	Facts known_pages;
	const bool fetch_pages = deps->database.with([&](db::Database& db) {
		visits = unsaved(db, since);
		hosts = hosts_of(visits);
		for (const Json& visit : visits.items()) urls.push_back(visit.at("url").as_string());
		std::vector<std::string> domains;
		append_known(domains, hosts);
		known_sites = sites(db, domains);
		known_pages = pages(db, urls);
		return settings::feature_enabled(settings::load(db), "page_metadata_auto_fetch");
	});
	if (fetch_pages) {
		for (const std::string& url : urls) {
			if (!known_pages.contains(url)) deps->look_up_page(url);
		}
	}

	Json items = Json::array();
	std::size_t at = 0;
	for (const Json& visit : visits.items()) {
		const std::optional<std::string>& host = hosts[at++];
		Json item = visit;
		item.set("domain", host ? Json(*host) : Json());
		item.set("catalog", pick(find_fact(known_sites, host), {
			{ "site_name", "site_name" }, { "description", "description" }, { "can_do", "can_do" }, { "kind", "kind" }, { "title", "title" }, { "status", "status" },
		}));
		item.set("page", page_view(find_fact(known_pages, visit.at("url").as_string()), host));
		items.push_back(std::move(item));
	}
	return http::json_reply(Json::object({ { "items", std::move(items) } }));
}

Reply list_suggested(const Deps& deps, const RequestContext& ctx) {
	const double days = http::days_query(ctx, kDefaultSuggestionDays);
	Json visits;
	std::vector<std::string> saved;
	deps->database.with([&](db::Database& db) {
		visits = recent_unsaved(db, days);
		saved = bookmarked_urls(db);
	});
	return http::json_reply(Json::object({ { "items", rank_suggestions(visits, saved) } }));
}

Reply count_unsaved(const Deps& deps, const RequestContext&) {
	return http::json_reply(Json::object({ { "count", deps->database.with(count_unsaved_today) } }));
}

//本文の urls。配列でなければ nullptr
const Json* url_list(const Json& body) {
	const Json* urls = body.find("urls");
	return urls && urls->is_array() ? urls : nullptr;
}

Reply forget(const Deps& deps, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const Json* urls = url_list(body);
	if (!urls) return http::error_reply("urls[] required", 400);
	std::vector<std::string> known;
	for (const Json& url : urls->items()) {
		if (url.is_string()) known.push_back(url.as_string());
	}
	const std::int64_t removed = deps->database.with([&](db::Database& db) { return remove(db, known); });
	return http::json_reply(Json::object({ { "ok", true }, { "removed", removed } }));
}

Reply bookmark_visits(const Deps& deps, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const Json* urls = url_list(body);
	if (!urls) return http::error_reply("urls[] required", 400);
	if (urls->items().size() > kMaxSavedUrls) return http::error_reply("urls must be " + std::to_string(kMaxSavedUrls) + " or fewer", 400);
	return http::json_reply(Json::object({ { "results", deps->save_urls(*urls) } }));
}

//Math.max(1, Math.min(max, Number(c.req.query(name)) || fallback))
double limit_query(const RequestContext& ctx, const char* name, double fallback, double max) {
	return std::clamp(http::number_query_or(ctx, name, fallback), 1.0, max);
}

Json with_sites(const Json& visits, const std::vector<std::optional<std::string>>& hosts, const Facts& known_sites) {
	Json out = Json::array();
	std::size_t at = 0;
	for (const Json& visit : visits.items()) {
		const std::optional<std::string>& host = hosts[at++];
		Json item = visit;
		item.set("domain", host ? Json(*host) : Json());
		item.set("catalog", pick(find_fact(known_sites, host), {
			{ "site_name", "site_name" }, { "kind", "kind" }, { "description", "description" }, { "status", "status" },
		}));
		out.push_back(std::move(item));
	}
	return out;
}

Json with_site_status(const Json& top_domains, const Facts& known_sites) {
	Json out = Json::array();
	for (const Json& domain : top_domains.items()) {
		const Json* site = find_fact(known_sites, domain.at("domain").as_string());
		Json item = domain;
		item.set("catalog_status", site ? site->at("status") : Json());
		out.push_back(std::move(item));
	}
	return out;
}

Reply browsing_on_day(const Deps& deps, const RequestContext& ctx) {
	const std::optional<std::string> date = http::date_query(ctx, "date");
	if (!date) return http::error_reply("invalid date", 400);
	const double visit_limit = limit_query(ctx, "visit_limit", 200, 2000);
	const double revisit_limit = limit_query(ctx, "revisit_limit", 100, 500);
	const double domain_limit = limit_query(ctx, "domain_limit", 30, 200);
	return deps->database.with([&](db::Database& db) {
		const Json visits = pages_on(db, *date, visit_limit);
		Json revisits = revisited_bookmarks_on(db, *date, revisit_limit);
		const Json top_domains = top_domains_on(db, *date, domain_limit);
		const Json totals = totals_on(db, *date);
		const std::vector<std::optional<std::string>> hosts = hosts_of(visits);
		std::vector<std::string> domains;
		append_known(domains, hosts);
		for (const Json& domain : top_domains.items()) domains.push_back(domain.at("domain").as_string());
		const Facts known_sites = sites(db, domains);
		return http::json_reply(Json::object({
			{ "date", *date }, { "visits", with_sites(visits, hosts, known_sites) }, { "revisits", std::move(revisits) },
			{ "top_domains", with_site_status(top_domains, known_sites) }, { "total_pages", totals.at("pages") }, { "total_visits", totals.at("visits") },
		}));
	});
}

}

http::Routes routes(RouteDeps route_deps) {
	const Deps deps = std::make_shared<const RouteDeps>(std::move(route_deps));
	const auto route = [&](const char* method, const char* path, Reply (*handler)(const Deps&, const RequestContext&)) {
		return portus::RouteDef(method, path, [deps, handler](RequestContext& ctx) { return handler(deps, ctx); });
	};
	return {
		route("GET", "/api/extension/status", extension_status),
		route("POST", "/api/access", record_access),
		route("GET", "/api/visits/unsaved", list_unsaved),
		route("GET", "/api/visits/suggested", list_suggested),
		route("GET", "/api/visits/unsaved/count", count_unsaved),
		route("DELETE", "/api/visits", forget),
		route("POST", "/api/visits/bookmark", bookmark_visits),
		route("GET", "/api/worklog/browsing", browsing_on_day),
	};
}

}
