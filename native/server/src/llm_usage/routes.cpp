// Domain: llm-observatory
#include "llm_usage/routes.hpp"

#include <exception>
#include <optional>
#include <string>
#include <utility>

#include <portus/util.hpp>

#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "js/coerce.hpp"
#include "llm_usage/dashboard.hpp"
#include "llm_usage/remaining.hpp"

namespace memoria::server::llm_usage {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr int kAccepted = 202;

const chains::Operation kRemaining{ .number = 0x1063, .root = "llm-remaining", .timeout_ms = 10'000, .lane = "llm-remaining", .max_running = 2, .is_same_machine_only = true, .is_read_only = true };
const chains::Operation kSync{ .number = 0x1064, .root = "llm-usage-sync", .timeout_ms = 3'600'000, .lane = kSyncLane, .is_same_machine_only = true, .is_durable = true };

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

chains::Order remaining_order(const RouteDeps& deps, const Json& params) {
	const auto written = [&](const char* name) { return params.at(name).is_null() ? std::nullopt : std::optional(js::to_string(params.at(name))); };
	Span span;
	try {
		span = parse_span(written("range"), written("from"), portus::now_ms());
	} catch (const InvalidSpan& error) {
		throw chains::invalid_argument(error.what());
	}
	if (const std::optional<std::string> reason = why_no_remaining(deps.env)) throw chains::not_configured(*reason);
	return { "", [deps, span](const chains::WorkPtr& work) {
		deps.chains.run_in_background(work, [env = deps.env, span](chains::Step& step) {
			return step.run({ .name = "series", .failure = "concordia-unavailable" }, [&](chains::Step& unit) {
				Json view = remaining_for_chain(fetch_remaining(span, env, unit.stop()));
				unit.result(Json::object({ { "points", view.at("points").items().size() } }));
				return view;
			});
		});
	} };
}

}

http::Routes routes(const RouteDeps& deps) {
	return {
		portus::RouteDef("GET", "/api/llm-usage", [deps](RequestContext& ctx) { return show_dashboard(deps, ctx); }),
		portus::RouteDef("GET", "/api/llm-usage/sync", [&sync = deps.sync](RequestContext&) { return http::json_reply(sync.status()); }),
		portus::RouteDef("GET", "/api/llm-usage/remaining", [deps](RequestContext& ctx) { return show_remaining(deps, ctx); }),
		chains::chain_only("/api/llm-usage/remaining", kRemaining, [deps](const RequestContext&, const Json& params) { return remaining_order(deps, params); }, deps.chains),
		chains::with_chain({ "POST", "/api/llm-usage/sync", [&sync = deps.sync](RequestContext&) { return http::json_reply(sync.start(), kAccepted); } }, kSync, [&sync = deps.sync](const RequestContext&, const Json&) {
			return chains::Order{ kOnlyTarget, [&sync](const chains::WorkPtr& work) { sync.start(work); } };
		}, deps.chains),
	};
}

}
