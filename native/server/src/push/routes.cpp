// Domain: service-runtime
#include "push/routes.hpp"

#include <cmath>
#include <utility>

#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "push/subscriptions.hpp"

namespace memoria::server::push {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

Reply subscribe(db::SharedDatabase& database, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const Json& keys = body.at("keys");
	if (!body.at("endpoint").is_string() || !keys.at("p256dh").is_string() || !keys.at("auth").is_string()) {
		return http::error_reply("subscription with keys.p256dh and keys.auth required", 400);
	}
	const auto header = ctx.headers.combined("user-agent");
	const NewSubscription sub = {
		body.at("endpoint"), keys.at("p256dh"), keys.at("auth"),
		body.at("label").is_string() ? body.at("label") : Json(),
		body.at("userAgent").is_string() ? body.at("userAgent") : header ? Json(*header) : Json(),
	};
	Json id = database.with([&](db::Database& db) { return save_subscription(db, sub); });
	return http::json_reply(Json::object({ { "id", std::move(id) }, { "ok", true } }));
}

Reply remove(db::SharedDatabase& database, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	if (!std::isfinite(id)) return http::error_reply("invalid id", 400);
	const bool removed = database.with([&](db::Database& db) { return remove_subscription(db, id); });
	return removed ? http::json_reply(Json::object({ { "ok", true } })) : http::error_reply("not found", 404);
}

Json test_payload(const Json& body) {
	return Json::object({
		{ "title", js::string_only(body.at("title")).value_or("Memoria テスト通知") },
		{ "body", js::string_only(body.at("body")).value_or("通知が届けば設定 OK です。") },
		{ "url", js::string_only(body.at("url")).value_or("/") },
		{ "icon", "/icon-192.svg" },
		{ "tag", "memoria-test" },
	});
}

const chains::Operation kTest{ .number = 0x1869, .root = "push-test", .timeout_ms = 90'000, .lane = "push-test", .is_same_machine_only = true, .is_durable = true };

}

http::Routes routes(db::SharedDatabase& database, const Sender& sender, chains::Ledger& ledger) {
	return {
		portus::RouteDef("GET", "/api/push/vapid-public-key", [&sender](RequestContext&) { return http::json_reply(Json::object({ { "publicKey", sender.public_key() } })); }),
		portus::RouteDef("POST", "/api/push/subscribe", [&database](RequestContext& ctx) { return subscribe(database, ctx); }),
		portus::RouteDef("GET", "/api/push/subscriptions",
			[&database](RequestContext&) { return http::json_reply(Json::object({ { "items", database.with(list_subscriptions) } })); }),
		portus::RouteDef("DELETE", "/api/push/subscriptions/{id}", [&database](RequestContext& ctx) { return remove(database, ctx); }),
		chains::with_chain(portus::RouteDef("POST", "/api/push/test", [&sender](RequestContext& ctx) { return http::json_reply(sender.send_to_all(test_payload(http::read_json_object(ctx)))); }), kTest,
			[&sender, &ledger](const RequestContext&, const Json& params) {
				return chains::Order{ "", [&sender, &ledger, payload = test_payload(params)](const chains::WorkPtr& work) {
					ledger.run_in_background(work, [&sender, payload](chains::Step& step) { return sender.send_to_all(payload, step); });
				} };
			}, ledger),
	};
}

}
