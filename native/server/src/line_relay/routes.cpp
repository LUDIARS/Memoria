// Domain: line-integration
#include "line_relay/routes.hpp"

#include <cstddef>
#include <exception>
#include <memory>
#include <optional>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "http/scoped_access.hpp"
#include "line_relay/links.hpp"
#include "line_relay/relay.hpp"
#include "line_relay/token.hpp"

namespace memoria::server::line_relay {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr std::size_t kMaxRequestBytes = 256 * 1024;

//つながっているトークは数だけを見せる
Json status_view(db::Database& db) {
	return Json::object({ { "token_set", is_token_issued(db) }, { "linked_talks", count_linked(db) } });
}

Reply receive(const ConversationDeps& deps, const RequestContext& ctx) {
	switch (deps.database.with([&](db::Database& db) { return check_token(db, ctx.headers.combined("authorization")); })) {
		case TokenCheck::not_configured: return http::error_reply("integration_not_configured", 503);
		case TokenCheck::rejected: return http::error_reply("relay_token_rejected", 401);
		case TokenCheck::ok: break;
	}
	if (ctx.body.size() > kMaxRequestBytes) return http::error_reply("bad_request", 400);
	const std::optional<Json> body = http::read_json(ctx);
	const std::optional<std::vector<Event>> events = body ? parse_events(*body) : std::nullopt;
	if (!events) return http::error_reply("bad_request", 400);
	try {
		return http::json_reply(reply_to(deps, *events));
	} catch (const std::exception&) {
		deps.log.error("[line-relay] request handling failed");		//理由の文には本文が入りうるので出さない
		return http::error_reply("line_relay_failed", 500);
	}
}

Reply issue(db::SharedDatabase& database) {
	return database.with([](db::Database& db) {
		std::string token = issue_token(db);
		Json out = status_view(db);
		out.set("token", std::move(token));
		return http::json_reply(out);
	});
}

Reply clear(db::SharedDatabase& database) {
	return database.with([](db::Database& db) {
		clear_token(db);
		return http::json_reply(status_view(db));
	});
}

Reply issue_code(db::SharedDatabase& database) {
	const LinkCode issued = database.with([](db::Database& db) { return issue_link_code(db, portus::now_ms()); });
	return http::json_reply(Json::object({ { "code", issued.code }, { "expires_at", issued.expires_at } }));
}

}

http::Routes routes(const ConversationDeps& deps, const EnvLookup& env) {
	db::SharedDatabase& database = deps.database;
	http::Routes out = {
		portus::RouteDef("POST", "/api/integrations/line/webhook", [shared = std::make_shared<const ConversationDeps>(deps)](RequestContext& ctx) { return receive(*shared, ctx); }),
	};
	http::append(out, http::require_scope(http::Scope::admin, env, {
		portus::RouteDef("GET", "/api/line/relay", [&database](RequestContext&) { return http::json_reply(database.with(status_view)); }),
		portus::RouteDef("POST", "/api/line/relay/token", [&database](RequestContext&) { return issue(database); }),
		portus::RouteDef("DELETE", "/api/line/relay/token", [&database](RequestContext&) { return clear(database); }),
		portus::RouteDef("POST", "/api/line/relay/link-code", [&database](RequestContext&) { return issue_code(database); }),
	}));
	return out;
}

}
