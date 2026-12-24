// Domain: ai-hub
#include <cmath>
#include <exception>
#include <optional>
#include <utility>

#include <portus/util.hpp>

#include "ai_hub/articles.hpp"
#include "ai_hub/routes.hpp"
#include "ai_hub/seeds.hpp"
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

//パスの番号のネタを work に渡す
template <class Work>
Reply with_seed(db::SharedDatabase& database, const RequestContext& ctx, Work work) {
	const double id = http::number_param(ctx, "id");
	if (!std::isfinite(id)) return http::error_reply("invalid id", 400);
	const Json seed = database.with([id](db::Database& db) { return find_seed(db, id); });
	return seed.is_null() ? http::error_reply("not found", 404) : work(seed);
}

Reply list_by_status(db::SharedDatabase& database, const RequestContext& ctx) {
	const std::string status = ctx.query_first("status").value_or("pending");		//空なら全部
	return http::json_reply(Json::object({ { "seeds", database.with([&](db::Database& db) { return list_seeds(db, status.empty() ? std::nullopt : std::optional(status)); }) } }));
}

Reply write_requested(const DigestDeps& deps, const Json& seed) {
	return making([&] {
		const Json article = write_seed(deps, seed);
		deps.database.with([&](db::Database& db) { finish_seed(db, seed.at("id").as_number(), article.at("id")); });
		return http::json_reply(Json::object({ { "article", article } }), 201);
	});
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

}

http::Routes making_routes(const RouteDeps& deps) {
	db::SharedDatabase& database = deps.digest.database;
	return {
		{ "GET", "/api/ai/seeds", [&database](RequestContext& ctx) { return list_by_status(database, ctx); } },
		{ "POST", "/api/ai/seeds/{id}/request", [&database, digest = deps.digest](RequestContext& ctx) {
			return with_seed(database, ctx, [&](const Json& seed) { return write_requested(digest, seed); });
		} },
		{ "POST", "/api/ai/seeds/{id}/dismiss", [&database](RequestContext& ctx) {
			return with_seed(database, ctx, [&](const Json& seed) {
				database.with([&](db::Database& db) { dismiss_seed(db, seed.at("id").as_number()); });
				return http::json_reply(Json::object({ { "ok", true } }));
			});
		} },
		{ "GET", "/api/ai/advice/latest", [&database](RequestContext&) { return http::json_reply(Json::object({ { "advice", database.with(latest_advice) } })); } },
		{ "GET", "/api/ai/digest/candidates", [&database](RequestContext& ctx) { return candidates(database, ctx); } },
		{ "POST", "/api/ai/digest/run-now", [digest = deps.digest](RequestContext& ctx) {
			return making([&] { return http::json_reply(make_digest(digest, asked_date(ctx, 1))); });
		} },
		{ "POST", "/api/ai/advice/run-now", [advice = deps.advice](RequestContext& ctx) {
			return making([&] { return http::json_reply(Json::object({ { "advice", make_advice(advice, asked_date(ctx, 0)) } })); });
		} },
	};
}

}
