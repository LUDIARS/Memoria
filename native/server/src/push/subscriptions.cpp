#include "push/subscriptions.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

#include "db/json_row.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"

namespace memoria::server::push {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

struct Subscription {
	Json endpoint;
	Json p256dh;
	Json auth;
	Json label;			//null なら前の値を残す
	Json user_agent;	//同上
};

Json value_or(const Json& value, const Json& fallback) {
	return value.is_null() ? fallback : value;
}

//同じ届け先がすでにあれば、止めたものも含めて使い直す。戻り値は行の番号
Json save(db::Database& db, const Subscription& sub) {
	if (sub.endpoint.as_string().empty() || sub.p256dh.as_string().empty() || sub.auth.as_string().empty()) {
		throw std::invalid_argument("endpoint, p256dh, auth are required");
	}
	const Json existing = db::select_one(db, "SELECT * FROM push_subscriptions WHERE endpoint = ?", { sub.endpoint });
	if (existing.is_null()) {
		return Json(db::execute(db, "INSERT INTO push_subscriptions (endpoint, p256dh, auth, label, user_agent) VALUES (?, ?, ?, ?, ?)",
			{ sub.endpoint, sub.p256dh, sub.auth, sub.label, sub.user_agent }).last_insert_rowid);
	}
	db::execute(db, "UPDATE push_subscriptions SET p256dh = ?, auth = ?, label = ?, user_agent = ?, revoked_at = NULL WHERE id = ?", {
		sub.p256dh, sub.auth, value_or(sub.label, existing.at("label")), value_or(sub.user_agent, existing.at("user_agent")), existing.at("id"),
	});
	return existing.at("id");
}

Reply subscribe(db::SharedDatabase& database, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const Json& keys = body.at("keys");
	if (!body.at("endpoint").is_string() || !keys.at("p256dh").is_string() || !keys.at("auth").is_string()) {
		return http::error_reply("subscription with keys.p256dh and keys.auth required", 400);
	}
	const auto header = ctx.headers.combined("user-agent");
	const Subscription sub = {
		body.at("endpoint"), keys.at("p256dh"), keys.at("auth"),
		body.at("label").is_string() ? body.at("label") : Json(),
		body.at("userAgent").is_string() ? body.at("userAgent") : header ? Json(*header) : Json(),
	};
	Json id = database.with([&](db::Database& db) { return save(db, sub); });
	return http::json_reply(Json::object({ { "id", std::move(id) }, { "ok", true } }));
}

//鍵 (p256dh・auth) は返さない
Reply list(db::SharedDatabase& database) {
	Json items = database.with([](db::Database& db) {
		return db::select_all(db, R"sql(
			SELECT id, endpoint, label, user_agent, created_at, revoked_at FROM push_subscriptions
			ORDER BY (revoked_at IS NOT NULL), created_at DESC)sql");
	});
	return http::json_reply(Json::object({ { "items", std::move(items) } }));
}

Reply remove(db::SharedDatabase& database, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	if (!std::isfinite(id)) return http::error_reply("invalid id", 400);
	const bool removed = database.with([&](db::Database& db) { return db::execute(db, "DELETE FROM push_subscriptions WHERE id = ?", { id }).changes > 0; });
	return removed ? http::json_reply(Json::object({ { "ok", true } })) : http::error_reply("not found", 404);
}

}

http::Routes subscription_routes(db::SharedDatabase& database) {
	return {
		portus::RouteDef("POST", "/api/push/subscribe", [&database](RequestContext& ctx) { return subscribe(database, ctx); }),
		portus::RouteDef("GET", "/api/push/subscriptions", [&database](RequestContext&) { return list(database); }),
		portus::RouteDef("DELETE", "/api/push/subscriptions/{id}", [&database](RequestContext& ctx) { return remove(database, ctx); }),
	};
}

}
