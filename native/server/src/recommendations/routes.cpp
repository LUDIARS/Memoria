// Domain: daily-briefing
#include "recommendations/routes.hpp"

#include <cmath>
#include <optional>
#include <string>
#include <utility>

#include <portus/text.hpp>

#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "db/json_row.hpp"
#include "db/parsed_column.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "llm/llm_config.hpp"
#include "net/web_url.hpp"
#include "recommendations/availability.hpp"
#include "recommendations/store.hpp"
#include "settings/store.hpp"

namespace memoria::server::recommendations {

using portus::Json;
using portus::Reply;
using portus::RequestContext;
using portus::RouteDef;

namespace {

constexpr std::size_t kMaxTitleUnits = 300;
constexpr std::size_t kMaxUrlUnits = 2000;
constexpr std::size_t kMaxReasonUnits = 1000;
constexpr double kDefaultRunLimit = 30;

//読めない・配列でない中身は空の配列
Json results_of(const Json& run) {
	Json items = db::parsed_or_null(run.at("results_json"));
	return items.is_array() ? items : Json::array();
}

Reply show_latest(db::SharedDatabase& database, Runs& runs, const EnvLookup& env) {
	const std::optional<std::string> reason = why_unavailable(database, env);
	Json not_useful = database.with(list_not_useful);
	if (reason) {
		return http::json_reply(Json::object({
			{ "available", false }, { "reason", *reason }, { "run", Json() }, { "items", Json::array() }, { "not_useful_items", std::move(not_useful) },
		}));
	}
	const Json latest = database.with(latest_done);
	Json run;
	if (!latest.is_null()) {
		run = Json::object();
		for (const char* column : { "id", "started_at", "finished_at", "result_count", "duration_ms", "model_sonnet", "model_opus" }) run.set(column, latest.at(column));
	}
	return http::json_reply(Json::object({
		{ "available", true }, { "running", runs.is_running() }, { "run", std::move(run) }, { "items", results_of(latest) }, { "not_useful_items", std::move(not_useful) },
	}));
}

std::string trimmed_text(const Json& value) {
	return std::string(portus::ecma_trim(value.as_string()));
}

Reply mark_not_useful(db::SharedDatabase& database, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const NotUseful item = { trimmed_text(body.at("title")), trimmed_text(body.at("url")), trimmed_text(body.at("reason")) };
	if (item.title.empty() || item.url.empty() || item.reason.empty()) return http::error_reply("title, url, reason are required", 400);
	if (portus::utf16_length(item.title) > kMaxTitleUnits || portus::utf16_length(item.url) > kMaxUrlUnits || portus::utf16_length(item.reason) > kMaxReasonUnits) {
		return http::error_reply("input is too long", 400);
	}
	const std::optional<net::WebUrl> url = net::parse_web_url(item.url);
	if (!url) return http::error_reply("url is invalid", 400);
	if (!net::is_http(*url)) return http::error_reply("url must use http or https", 400);
	return http::json_reply(Json::object({ { "ok", true }, { "item", database.with([&](db::Database& db) { return save_not_useful(db, item); }) } }));
}

bool wants_new(const Json& body) {
	const Json& force = body.at("force");
	return force == Json(true) || force == Json("true") || force == Json(1);
}

Reply start(const RouteDeps& deps, const RequestContext& ctx) {
	if (const std::optional<std::string> reason = why_unavailable(deps.database, deps.env)) return http::error_reply(*reason, 400);
	const bool replace = wants_new(http::read_json_object(ctx));
	if (!deps.maker.start(replace)) return http::error_reply("already_running", 409);
	return http::json_reply(Json::object({ { "ok", true }, { "started", true }, { "forced", replace } }));
}

//期限は、調べる 50 分と、まとめる 50 分と、余裕 1 分
const chains::Operation kRun{ .number = 0x1870, .root = "recommendation", .timeout_ms = 6'060'000, .lane = kLane, .max_running = kMaxRuns, .is_durable = true };

//作っている途中のものがあれば、そこへ相乗りする。force なら、それを取り消して作り直す
chains::Order order_run(const RouteDeps& deps, const Json& params) {
	if (const std::optional<std::string> reason = why_unavailable(deps.database, deps.env)) throw chains::not_configured(*reason);
	const bool replace = wants_new(params);
	return { replace ? "" : kNewest, [&maker = deps.maker, replace](const chains::WorkPtr& work) { maker.start(replace, work); } };
}

Reply show_run(db::SharedDatabase& database, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	if (!std::isfinite(id) || id <= 0) return http::error_reply("invalid id", 400);
	const Json run = database.with([&](db::Database& db) { return find_run(db, id); });
	if (run.is_null()) return http::error_reply("not_found", 404);
	return http::json_reply(Json::object({ { "run", run }, { "items", results_of(run) }, { "logs", db::parsed_or_null(run.at("agent_logs_json")) } }));
}

}

http::Routes routes(const RouteDeps& deps) {
	db::SharedDatabase& database = deps.database;
	Runs& runs = deps.runs;
	return {
		RouteDef("GET", "/api/recommendations", [&database, &runs, env = deps.env](RequestContext&) { return show_latest(database, runs, env); }),
		RouteDef("POST", "/api/recommendations/not-useful", [&database](RequestContext& ctx) { return mark_not_useful(database, ctx); }),
		chains::with_chain(RouteDef("POST", "/api/recommendations/run", [deps](RequestContext& ctx) { return start(deps, ctx); }), kRun,
			[deps](const RequestContext&, const Json& params) { return order_run(deps, params); }, deps.chains),
		RouteDef("POST", "/api/recommendations/cancel", [&runs](RequestContext&) {
			const Runs::Cancelled cancelled = runs.cancel("user_cancelled");
			return http::json_reply(Json::object({ { "ok", true }, { "dbCancelled", cancelled.rows }, { "hadInFlight", cancelled.had_in_flight } }));
		}),
		RouteDef("GET", "/api/recommendations/runs", [&database](RequestContext& ctx) {
			const double limit = http::number_query_or(ctx, "limit", kDefaultRunLimit);
			return http::json_reply(Json::object({ { "items", database.with([&](db::Database& db) { return list_runs(db, limit); }) } }));
		}),
		RouteDef("GET", "/api/recommendations/runs/{id}", [&database](RequestContext& ctx) { return show_run(database, ctx); }),
	};
}

}
