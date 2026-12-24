// Domain: line-integration
#include "line/routes.hpp"

#include <utility>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "http/scoped_access.hpp"

namespace memoria::server::line {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr int kConflict = 409;

Reply update(db::SharedDatabase& database, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	return database.with([&](db::Database& db) {
		if (const std::optional<std::string> problem = save_settings(db, body)) return http::json_reply(Json::object({ { "ok", false }, { "reason", *problem } }), 400);
		Json out = Json::object({ { "ok", true } });
		const Json view = settings_view(load_settings(db));
		for (const auto& [key, value] : view.members()) out.set(key, value);
		return http::json_reply(out);
	});
}

Reply send_test(db::SharedDatabase& database, const Api& api) {
	const PushResult result = push_text(api, database.with(load_settings), "🔔 Memoria からのテスト送信です");
	return http::json_reply(Json::object({ { "ok", result.is_ok }, { "reason", result.is_ok ? Json() : Json(result.reason) } }), result.is_ok ? 200 : kConflict);
}

}

http::Routes routes(db::SharedDatabase& database, const EnvLookup& env, const Api& api) {
	return http::require_scope(http::Scope::admin, env, {
		portus::RouteDef("GET", "/api/line/settings", [&database](RequestContext&) { return http::json_reply(settings_view(database.with(load_settings))); }),
		portus::RouteDef("PUT", "/api/line/settings", [&database](RequestContext& ctx) { return update(database, ctx); }),
		portus::RouteDef("POST", "/api/line/test", [&database, api](RequestContext&) { return send_test(database, api); }),
	});
}

}
