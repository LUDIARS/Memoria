// Domain: llm-observatory
#include "llm_usage/routes.hpp"

#include <exception>
#include <utility>

#include <portus/util.hpp>

#include "http/reply.hpp"
#include "llm_usage/dashboard.hpp"
#include "llm_usage/remaining.hpp"

namespace memoria::server::llm_usage {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr int kAccepted = 202;

Reply show_dashboard(const RouteDeps& deps, const RequestContext& ctx) {
	const std::int64_t now_ms = portus::now_ms();
	Period period;
	try {
		period = parse_period(ctx.query_first("from"), ctx.query_first("to"), now_ms);
	} catch (const InvalidPeriod& error) {
		return http::error_reply(error.what(), 400);
	}
	Json view = deps.database.with([&](db::Database& db) { return dashboard(db, period, deps.env, now_ms); });
	view.set("sync", deps.sync.status());
	return http::json_reply(view);
}

Reply show_remaining(const RouteDeps& deps, const RequestContext& ctx) {
	try {
		return http::json_reply(fetch_remaining(parse_span(ctx.query_first("range"), ctx.query_first("from"), portus::now_ms()), deps.env, deps.stop));
	} catch (const InvalidSpan& error) {
		return http::error_reply(error.what(), 400);
	} catch (const RemainingRefusal& error) {
		return http::error_reply(error.what(), 502);
	} catch (const runtime::Stopped&) {
		return http::error_reply("stopping", 503);
	} catch (const std::exception&) {
		return http::error_reply("Concordia から残量を取得できませんでした", 502);
	}
}

}

http::Routes routes(const RouteDeps& deps) {
	return {
		portus::RouteDef("GET", "/api/llm-usage", [deps](RequestContext& ctx) { return show_dashboard(deps, ctx); }),
		portus::RouteDef("GET", "/api/llm-usage/sync", [&sync = deps.sync](RequestContext&) { return http::json_reply(sync.status()); }),
		portus::RouteDef("GET", "/api/llm-usage/remaining", [deps](RequestContext& ctx) { return show_remaining(deps, ctx); }),
		portus::RouteDef("POST", "/api/llm-usage/sync", [&sync = deps.sync](RequestContext&) { return http::json_reply(sync.start(), kAccepted); }),
	};
}

}
