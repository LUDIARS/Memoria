// Domain: release-watch
#include "release_watch/routes.hpp"

#include <optional>
#include <string>

#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "release_watch/config_check.hpp"
#include "release_watch/settings.hpp"

namespace memoria::server::release_watch {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

const chains::Operation kRefresh{ .number = 0x1810, .root = "release-refresh", .timeout_ms = 7'200'000, .lane = kLane, .is_same_machine_only = true, .is_durable = true };

Reply replace_config(db::SharedDatabase& database, const RequestContext& ctx) {
	const CheckedConfig checked = check_config(http::read_json(ctx).value_or(Json()));
	if (!checked.issues.items().empty()) return http::json_reply(Json::object({ { "error", "invalid release-watch config" }, { "issues", checked.issues } }), 400);
	return http::json_reply(database.with([&](db::Database& db) { return save_config(db, checked.config); }));
}

Reply refresh(db::SharedDatabase& database, Collector& collector, const RequestContext& ctx) {
	const std::optional<std::string> source = http::text_query(ctx, "source");
	if (source && !has_source(database.with(load_config), *source)) return http::error_reply("unknown source", 404);
	try {
		const std::optional<Json> digest = collector.refresh(source);
		return digest ? http::json_reply(Json::object({ { "digest", *digest } })) : http::error_reply("release crawl already running", 409);
	} catch (const runtime::Stopped&) {
		return http::error_reply("stopping", 503);
	}
}

}

http::Routes routes(db::SharedDatabase& database, Collector& collector, chains::Ledger& ledger) {
	return {
		portus::RouteDef("GET", "/api/release-watch/config", [&database](RequestContext&) { return http::json_reply(database.with(load_config)); }),
		portus::RouteDef("PUT", "/api/release-watch/config", [&database](RequestContext& ctx) { return replace_config(database, ctx); }),
		portus::RouteDef("GET", "/api/release-watch/digest", [&database, &collector](RequestContext&) {
			return http::json_reply(Json::object({ { "digest", database.with(load_digest) }, { "busy", collector.is_busy() } }));
		}),
		chains::with_chain(portus::RouteDef("POST", "/api/release-watch/refresh", [&database, &collector](RequestContext& ctx) { return refresh(database, collector, ctx); }), kRefresh,
			[&database, &collector](const RequestContext&, const Json& params) {
				const std::optional<std::string> source = js::string_only(params.at("source"));
				if (source && !has_source(database.with(load_config), *source)) throw chains::not_found("unknown source");
				return chains::Order{ source.value_or(kEverySource), [&collector, source](const chains::WorkPtr& work) { collector.start(source, work); } };
			}, ledger),
	};
}

}
