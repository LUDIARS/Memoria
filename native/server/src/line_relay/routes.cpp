// Domain: line-integration
#include "line_relay/routes.hpp"

#include <cstddef>
#include <exception>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "http/scoped_access.hpp"
#include "line_relay/links.hpp"
#include "line_relay/relay.hpp"
#include "line_relay/talk_turns.hpp"
#include "line_relay/token.hpp"

namespace memoria::server::line_relay {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr std::size_t kMaxRequestBytes = 256 * 1024;

const chains::Operation kRelay{ .number = 0x106a, .root = "line-relay", .timeout_ms = 620'000, .lane = "line-relay", .max_running = 4, .is_same_machine_only = true, .is_durable = true };

struct Relaying {
	ConversationDeps deps;
	chains::Ledger& chains;
	TalkTurns turns;
};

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

chains::Order relay_order(const std::shared_ptr<Relaying>& relaying, const RequestContext& ctx, const Json& params) {
	switch (relaying->deps.database.with([&](db::Database& db) { return check_token(db, ctx.headers.combined("authorization")); })) {
		case TokenCheck::not_configured: throw chains::not_configured("integration_not_configured");
		case TokenCheck::rejected: throw chains::Refusal(401, "MEMORIA_UNAUTHENTICATED", "relay_token_rejected");
		case TokenCheck::ok: break;
	}
	std::optional<std::vector<Event>> events = ctx.body.size() > kMaxRequestBytes ? std::nullopt : parse_events(params);
	if (!events) throw chains::invalid_argument("bad_request");
	//中身の違う要求なので、相乗りさせない
	return { "", [relaying, events = std::move(*events)](const chains::WorkPtr& work) {
		std::set<std::string> talks;
		for (const Event& event : events) talks.insert(event.talk);
		relaying->chains.run_in_background(work, [relaying, events, turn = relaying->turns.take(std::move(talks))](chains::Step& step) {
			turn->wait(step.stop());
			return reply_to(relaying->deps, events, step);
		});
	} };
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

http::Routes routes(const ConversationDeps& deps, const EnvLookup& env, chains::Ledger& ledger) {
	db::SharedDatabase& database = deps.database;
	const auto relaying = std::make_shared<Relaying>(deps, ledger);
	http::Routes out = {
		chains::with_chain({ "POST", "/api/integrations/line/webhook", [relaying](RequestContext& ctx) { return receive(relaying->deps, ctx); } }, kRelay,
			[relaying](const RequestContext& ctx, const Json& params) { return relay_order(relaying, ctx, params); }, ledger),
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
