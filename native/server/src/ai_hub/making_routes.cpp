// Domain: ai-hub
#include <cmath>
#include <exception>
#include <optional>
#include <utility>

#include <portus/util.hpp>

#include "ai_hub/articles.hpp"
#include "ai_hub/routes.hpp"
#include "ai_hub/seeds.hpp"
#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "js/local_time.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::ai_hub {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

const chains::Operation kWriteSeed{ .number = 0x1022, .root = "seed-article", .timeout_ms = 370'000, .lane = kSeedLane, .max_running = 2, .is_same_machine_only = true, .is_durable = true };
const chains::Operation kDigest{ .number = 0x1023, .root = "ai-digest", .timeout_ms = 560'000, .lane = kDigestLane, .is_same_machine_only = true, .is_durable = true };
const chains::Operation kAdvice{ .number = 0x1024, .root = "ai-advice", .timeout_ms = 220'000, .lane = kAdviceLane, .is_same_machine_only = true, .is_durable = true };

//LLM に頼む経路。失敗は理由を付けて 500、本体が終わるときに打ち切られたら 503
template <class Work>
Reply making(Work work) {
	try {
		return work();
	} catch (const runtime::Stopped&) {
		return http::error_reply("stopping", 503);
	} catch (const std::exception& error) {
		return http::error_reply(error.what(), 500);
	}
}

//パスの番号のネタ。無ければ chains::Refusal
Json seed_in_path(db::SharedDatabase& database, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	if (!std::isfinite(id)) throw chains::invalid_argument("invalid id");
	Json seed = database.with([id](db::Database& db) { return find_seed(db, id); });
	if (seed.is_null()) throw chains::not_found("not found");
	return seed;
}

//パスの番号のネタを work に渡す
template <class Work>
Reply with_seed(db::SharedDatabase& database, const RequestContext& ctx, Work work) {
	try {
		return work(seed_in_path(database, ctx));
	} catch (const chains::Refusal& refusal) {
		return http::error_reply(refusal.what(), refusal.status());
	}
}

Reply list_by_status(db::SharedDatabase& database, const RequestContext& ctx) {
	const std::string status = ctx.query_first("status").value_or("pending");		//空なら全部
	return http::json_reply(Json::object({ { "seeds", database.with([&](db::Database& db) { return list_seeds(db, status.empty() ? std::nullopt : std::optional(status)); }) } }));
}

Reply write_requested(const DigestDeps& deps, const Json& seed) {
	return making([&] { return http::json_reply(Json::object({ { "article", write_seed(deps, seed) } }), 201); });
}

Reply candidates(db::SharedDatabase& database, const RequestContext& ctx) {
	const std::optional<std::string> from = http::date_query(ctx, "from");
	const std::optional<std::string> to = http::date_query(ctx, "to");
	if (!from || !to) return http::error_reply("from/to (YYYY-MM-DD) required", 400);
	return http::json_reply(Json::object({ { "days", database.with([&](db::Database& db) { return days_with_diary(db, *from, *to); }) } }));
}

//本文の date。無ければ今日から days_back 日前
std::string asked_date(const RequestContext& ctx, int days_back) {
	const Json body = http::read_json_object(ctx);
	const std::string date = body.at("date").is_string() ? js::trimmed(body.at("date")) : "";
	return date.empty() ? js::local_date_shifted(portus::now_ms(), -days_back) : date;
}

//チェーンの params の date。省けば今日から days_back 日前
std::string chosen_date(const Json& params, int days_back) {
	const Json& date = params.at("date");
	if (date.is_null()) return js::local_date_shifted(portus::now_ms(), -days_back);
	if (!http::looks_like_date(date.as_string())) throw chains::invalid_argument("invalid date");
	return date.as_string();
}

chains::Order seed_order(const DigestDeps& deps, const RequestContext& ctx) {
	Json seed = seed_in_path(deps.database, ctx);
	std::string target = js::to_string(seed.at("id"));
	return { std::move(target), [deps, seed = std::move(seed)](const chains::WorkPtr& work) { start_seed(deps, seed, work); } };
}

chains::Order digest_order(const DigestDeps& deps, const Json& params) {
	const std::string date = chosen_date(params, 1);
	return { date, [deps, date](const chains::WorkPtr& work) { start_digest(deps, date, work); } };
}

chains::Order advice_order(const AdviceDeps& deps, const Json& params) {
	return { kAdviceTarget, [deps, date = chosen_date(params, 0)](const chains::WorkPtr& work) { start_advice(deps, date, work); } };
}

}

http::Routes making_routes(const RouteDeps& deps) {
	db::SharedDatabase& database = deps.digest.database;
	chains::Ledger& ledger = deps.digest.chains;
	const DigestDeps digest = deps.digest;
	const AdviceDeps advice = deps.advice;
	return {
		{ "GET", "/api/ai/seeds", [&database](RequestContext& ctx) { return list_by_status(database, ctx); } },
		chains::with_chain({ "POST", "/api/ai/seeds/{id}/request", [&database, digest](RequestContext& ctx) {
			return with_seed(database, ctx, [&](const Json& seed) { return write_requested(digest, seed); });
		} }, kWriteSeed, [digest](const RequestContext& ctx, const Json&) { return seed_order(digest, ctx); }, ledger),
		{ "POST", "/api/ai/seeds/{id}/dismiss", [&database](RequestContext& ctx) {
			return with_seed(database, ctx, [&](const Json& seed) {
				database.with([&](db::Database& db) { dismiss_seed(db, seed.at("id").as_number()); });
				return http::json_reply(Json::object({ { "ok", true } }));
			});
		} },
		{ "GET", "/api/ai/advice/latest", [&database](RequestContext&) { return http::json_reply(Json::object({ { "advice", database.with(latest_advice) } })); } },
		{ "GET", "/api/ai/digest/candidates", [&database](RequestContext& ctx) { return candidates(database, ctx); } },
		chains::with_chain({ "POST", "/api/ai/digest/run-now", [digest](RequestContext& ctx) {
			return making([&] { return http::json_reply(make_digest(digest, asked_date(ctx, 1))); });
		} }, kDigest, [digest](const RequestContext&, const Json& params) { return digest_order(digest, params); }, ledger),
		chains::with_chain({ "POST", "/api/ai/advice/run-now", [advice](RequestContext& ctx) {
			return making([&] { return http::json_reply(Json::object({ { "advice", make_advice(advice, asked_date(ctx, 0)) } })); });
		} }, kAdvice, [advice](const RequestContext&, const Json& params) { return advice_order(advice, params); }, ledger),
	};
}

}
