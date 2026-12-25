// Domain: furusato-gifts
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "furusato/records.hpp"
#include "furusato/request_body.hpp"
#include "furusato/routes.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/local_time.hpp"

namespace memoria::server::furusato {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

//自治体・品名・金額 (0 より大きい) が揃っていなければ nullopt
std::optional<Json> read_gift(const Json& body) {
	const std::int64_t now = portus::now_ms();
	const std::string municipality(portus::ecma_trim(body.at("municipality").as_string()));
	const std::string product_name(portus::ecma_trim(body.at("product_name").as_string()));
	const Json amount = rounded_or_null(body, "amount_yen");
	if (municipality.empty() || product_name.empty() || !(amount.as_number() > 0)) return std::nullopt;
	const Json year = rounded_or_null(body, "year");
	const Json donated_at = text_or_null(body, "donated_at");
	Json gift = Json::object({
		{ "year", year.is_number() ? year : Json(js::local_time(now).year) }, { "municipality", municipality }, { "product_name", product_name }, { "amount_yen", amount },
		{ "donated_at", donated_at.is_string() ? donated_at : Json(js::local_date(now)) },
	});
	for (const char* key : { "category", "expected_ship_start", "expected_ship_end", "arrived_at", "source_url", "image_url", "memo" }) gift.set(key, text_or_null(body, key));
	return gift;
}

//文字列か null の項目と、数の項目だけを直す。無くせない項目が null なら nullopt
std::optional<Json> read_gift_patch(const Json& body) {
	for (const char* key : { "municipality", "product_name" }) {
		if (const Json* value = body.find(key); value && value->is_null()) return std::nullopt;
	}
	Json patch = Json::object();
	for (const char* key : { "municipality", "product_name", "category", "donated_at", "expected_ship_start", "expected_ship_end", "arrived_at", "source_url", "image_url", "memo" }) {
		const Json* value = body.find(key);
		if (value && (value->is_string() || value->is_null())) patch.set(key, *value);
	}
	for (const char* key : { "year", "amount_yen" }) if (const Json number = rounded_or_null(body, key); number.is_number()) patch.set(key, number);
	return patch;
}

Reply list(const GiftAppDeps& deps, const RequestContext& ctx) {
	const double year = http::number_query(ctx, "year", std::nan(""));
	const std::optional<double> wanted = std::isfinite(year) ? std::optional(year) : std::nullopt;
	return http::json_reply(Json::object({ { "gifts", deps.database.with([&](db::Database& db) { return list_gifts(db, wanted); }) } }));
}

Reply add(const GiftAppDeps& deps, const RequestContext& ctx) {
	const std::optional<Json> gift = read_gift(read_body(ctx));
	if (!gift) return refusal("municipality / product_name / amount_yen は必須", 400);
	return deps.database.with([&](db::Database& db) {
		const Json saved = insert_gift(db, *gift);
		deps.record_donation(db, saved.at("amount_yen").as_number());
		return http::json_reply(Json::object({ { "ok", true }, { "gift", saved } }));
	});
}

Reply show(const GiftAppDeps& deps, const RequestContext& ctx) {
	const Json gift = deps.database.with([id = http::number_param(ctx, "id")](db::Database& db) { return find_gift(db, id); });
	return gift.is_null() ? refusal("not found", 404) : http::json_reply(Json::object({ { "gift", gift } }));
}

Reply edit(const GiftAppDeps& deps, const RequestContext& ctx) {
	const std::optional<Json> patch = read_gift_patch(read_body(ctx));
	if (!patch) return refusal("municipality / product_name は空にできません", 400);
	const Json gift = deps.database.with([&, id = http::number_param(ctx, "id")](db::Database& db) { return update_gift(db, id, *patch); });
	return gift.is_null() ? refusal("not found", 404) : http::json_reply(Json::object({ { "ok", true }, { "gift", gift } }));
}

Reply erase(const GiftAppDeps& deps, const RequestContext& ctx) {
	deps.database.with([id = http::number_param(ctx, "id")](db::Database& db) { delete_gift(db, id); });
	return http::json_reply(Json::object({ { "ok", true } }));
}

}

http::Routes gift_routes(const GiftAppDeps& deps) {
	const auto route = [&](const char* method, const char* path, Reply (*handler)(const GiftAppDeps&, const RequestContext&)) {
		return portus::RouteDef(method, path, [deps, handler](RequestContext& ctx) { return handler(deps, ctx); });
	};
	return {
		route("GET", "/api/gifts", list),
		route("POST", "/api/gifts", add),
		route("GET", "/api/gifts/{id}", show),
		route("PATCH", "/api/gifts/{id}", edit),
		route("DELETE", "/api/gifts/{id}", erase),
	};
}

}
