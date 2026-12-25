// Domain: feed-ingestion
#include "rss/routes.hpp"

#include <cmath>
#include <optional>
#include <string>
#include <utility>

#include <portus/text.hpp>

#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "net/fetch_error.hpp"
#include "net/web_url.hpp"
#include "rss/discover.hpp"
#include "rss/feed_settings.hpp"
#include "rss/feeds.hpp"
#include "rss/fetch_feed.hpp"
#include "rss/presets.hpp"
#include "rss/text.hpp"

namespace memoria::server::rss {

using portus::Json;
using portus::Reply;
using portus::RequestContext;
using portus::RouteDef;

namespace {

constexpr std::size_t kMaxCategoryUnits = 40;
constexpr std::size_t kMaxTitleUnits = 200;
const chains::Operation kCreate{ .number = 0x1800, .root = "rss-feed-create", .timeout_ms = 340'000, .lane = kFeedLane, .max_running = 4, .is_same_machine_only = true, .is_durable = true };
const chains::Operation kRefresh{ .number = 0x1801, .root = "rss-feed-refresh", .timeout_ms = 340'000, .lane = kFeedLane, .max_running = 4, .is_same_machine_only = true, .is_durable = true };
const chains::Operation kRound{ .number = 0x1802, .root = "rss-round", .timeout_ms = 1'000'000, .lane = kRoundLane, .is_same_machine_only = true, .is_durable = true };

constexpr std::chrono::milliseconds kDiscoverTimeout{ 9'000 };		//画面とほかのサービスは 10 秒で諦めるので、それより先に答える

std::optional<net::WebUrl> read_web_url(const Json& value) {
	if (!value.is_string()) return std::nullopt;
	std::optional<net::WebUrl> url = net::parse_web_url(portus::ecma_trim(value.as_string()));
	return url && net::is_http(*url) ? url : std::nullopt;
}

//本文の url。取りに行ってよいものでなければ chains::Refusal
net::WebUrl public_url(const Json& body) {
	std::optional<net::WebUrl> url = read_web_url(body.at("url"));
	if (!url) throw chains::invalid_argument("valid http(s) url required");
	if (!is_fetchable(*url)) throw chains::invalid_argument("url not allowed (internal/private address)");
	return *std::move(url);
}

//本文の url を読み、取りに行ってよいものだけを action(URL, 本文) へ渡す
template <class Action>
Reply with_public_url(const RequestContext& ctx, Action action) {
	const Json body = http::read_json_object(ctx);
	try {
		return action(public_url(body), body);
	} catch (const chains::Refusal& refusal) {
		return http::error_reply(refusal.what(), refusal.status());
	}
}

Json discover(const RouteDeps& deps, const net::WebUrl& site) {
	std::string body;
	try {
		body = fetch_feed(site.href(), kDiscoverTimeout, deps.stop);
	} catch (const net::FetchError&) {
		return Json::array();		//開けないページには、登録できるものが無い
	}
	const std::vector<FoundFeed> feeds = find_feeds(body, site);
	return deps.database.with([&](db::Database& db) {
		Json items = Json::array();
		for (const FoundFeed& feed : feeds) {
			items.push_back(Json::object({
				{ "url", feed.url }, { "title", feed.title ? Json(*feed.title) : Json() }, { "kind", feed_kind(feed.url) }, { "alreadyRegistered", is_registered(db, feed.url) },
			}));
		}
		return items;
	});
}

NewFeed read_feed(const net::WebUrl& url, const Json& body) {
	NewFeed feed{ .url = url.href(), .kind = body.at("kind").as_string(), .category = std::nullopt };
	if (feed.kind != "hatena" && feed.kind != "google_trends" && feed.kind != "rss") feed.kind = feed_kind(feed.url);
	if (const std::string category(portus::ecma_trim(body.at("category").as_string())); !category.empty()) feed.category = slice_units(category, kMaxCategoryUnits);
	return feed;
}

Reply register_feed(const RouteDeps& deps, const net::WebUrl& url, const Json& body) {
	const NewFeed feed = read_feed(url, body);
	const std::optional<double> id = deps.database.with([&](db::Database& db) { return add_feed(db, feed); });
	if (!id) return http::json_reply(Json::object({ { "error", "already registered" }, { "duplicate", true } }), 409);
	deps.background.visit_soon(*id);
	return http::json_reply(Json::object({
		{ "id", *id }, { "url", feed.url }, { "kind", feed.kind }, { "category", feed.category ? Json(*feed.category) : Json() }, { "queued", true },
	}));
}

Json find_row(const RouteDeps& deps, double id) {
	return deps.database.with([&](db::Database& db) { return find_feed(db, id); });
}

Reply edit_feed(const RouteDeps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	if (find_row(deps, id).is_null()) return http::error_reply("not found", 404);
	const Json body = http::read_json_object(ctx);
	FeedPatch patch;
	if (body.at("enabled").is_bool()) patch.enabled = body.at("enabled").as_bool();
	if (body.at("category").is_string()) patch.category = slice_units(body.at("category").as_string(), kMaxCategoryUnits);
	if (body.at("title").is_string()) patch.title = slice_units(body.at("title").as_string(), kMaxTitleUnits);
	return deps.database.with([&](db::Database& db) {
		update_feed(db, id, patch);
		return http::json_reply(Json::object({ { "ok", true }, { "feed", find_feed(db, id) } }));
	});
}

Reply delete_feed(const RouteDeps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	if (!std::isfinite(id)) return http::error_reply("invalid id", 400);
	if (!deps.database.with([&](db::Database& db) { return remove_feed(db, id); })) return http::error_reply("not found", 404);
	return http::json_reply(Json::object({ { "ok", true }, { "id", id } }));
}

Reply refresh_feed(const RouteDeps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	if (find_row(deps, id).is_null()) return http::error_reply("not found", 404);
	Json result = deps.collector.refresh(id).to_json();
	result.set("feed", find_row(deps, id));
	return http::json_reply(result);
}

Reply change_settings(const RouteDeps& deps, const RequestContext& ctx) {
	const std::optional<Json> body = http::read_json(ctx);
	if (!body || !js::truthy(*body)) return http::error_reply("body required", 400);
	const settings::Patch patch = read_settings_patch(body->is_object() ? *body : Json::object());
	return deps.database.with([&](db::Database& db) {
		settings::save(db, patch);
		return http::json_reply(feed_settings(db).to_json());
	});
}

}

http::Routes feed_routes(const RouteDeps& deps) {
	Collector& collector = deps.collector;
	return {
		RouteDef("GET", "/api/rss/presets", [](RequestContext&) { return http::json_reply(Json::object({ { "items", presets() } })); }),
		RouteDef("POST", "/api/rss/discover", [deps](RequestContext& ctx) {
			return with_public_url(ctx, [&](const net::WebUrl& url, const Json&) { return http::json_reply(Json::object({ { "items", discover(deps, url) } })); });
		}),
		RouteDef("GET", "/api/rss/feeds", [deps](RequestContext&) { return http::json_reply(Json::object({ { "items", deps.database.with(list_feeds) } })); }),
		chains::with_chain(RouteDef("POST", "/api/rss/feeds", [deps](RequestContext& ctx) {
			return with_public_url(ctx, [&](const net::WebUrl& url, const Json& body) { return register_feed(deps, url, body); });
		}), kCreate, [&collector](const RequestContext&, const Json& params) {
			NewFeed feed = read_feed(public_url(params), params);
			std::string target = feed.url;
			return chains::Order{ std::move(target), [&collector, feed = std::move(feed)](const chains::WorkPtr& work) { collector.start_feed(feed, work); } };
		}, deps.chains),
		RouteDef("PATCH", "/api/rss/feeds/{id}", [deps](RequestContext& ctx) { return edit_feed(deps, ctx); }),
		RouteDef("DELETE", "/api/rss/feeds/{id}", [deps](RequestContext& ctx) { return delete_feed(deps, ctx); }),
		chains::with_chain(RouteDef("POST", "/api/rss/feeds/{id}/refresh", [deps](RequestContext& ctx) { return refresh_feed(deps, ctx); }), kRefresh, [deps](const RequestContext& ctx, const Json&) {
			const double id = http::number_param(ctx, "id");
			if (find_row(deps, id).is_null()) throw chains::not_found("not found");
			return chains::Order{ js::to_string(id), [&collector = deps.collector, id](const chains::WorkPtr& work) { collector.start_refresh(id, work); } };
		}, deps.chains),
		chains::with_chain(RouteDef("POST", "/api/rss/refresh", [&collector](RequestContext&) { return http::json_reply(collector.visit_all().to_json()); }), kRound, [&collector](const RequestContext&, const Json&) {
			return chains::Order{ kRoundTarget, [&collector](const chains::WorkPtr& work) { collector.start_round(work); } };
		}, deps.chains),
		RouteDef("GET", "/api/rss/settings", [deps](RequestContext&) { return http::json_reply(deps.database.with(feed_settings).to_json()); }),
		RouteDef("PATCH", "/api/rss/settings", [deps](RequestContext& ctx) { return change_settings(deps, ctx); }),
	};
}

}
