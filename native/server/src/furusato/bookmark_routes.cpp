// Domain: furusato-gifts
#include <algorithm>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>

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

bool is_status(std::string_view text) {
	constexpr std::string_view kStatuses[] = { "watching", "donated", "dismissed" };
	return std::ranges::find(kStatuses, text) != std::end(kStatuses);
}

//URL と品名が無ければ nullopt
std::optional<Json> read_bookmark(const Json& body) {
	const std::string url(portus::ecma_trim(body.at("url").as_string()));
	const std::string product_name(portus::ecma_trim(body.at("product_name").as_string()));
	if (url.empty() || product_name.empty()) return std::nullopt;
	Json bookmark = Json::object({ { "url", url }, { "product_name", product_name }, { "amount_yen", rounded_or_null(body, "amount_yen") } });
	for (const char* key : { "site", "municipality", "image_url", "category", "memo" }) bookmark.set(key, text_or_null(body, key));
	return bookmark;
}

//気になる品を、寄付した返礼品にする
Json gift_from(const Json& bookmark, const Json& body) {
	const std::int64_t now = portus::now_ms();
	const auto first_text = [](std::string_view first, std::string_view second, std::string_view third) { return std::string(!first.empty() ? first : !second.empty() ? second : third); };
	const Json year = rounded_or_null(body, "year");
	const Json donated_at = text_or_null(body, "donated_at");
	return Json::object({
		{ "year", year.is_number() ? year : Json(js::local_time(now).year) },
		{ "municipality", first_text(body.at("municipality").as_string(), bookmark.at("municipality").as_string(), "不明") },
		{ "product_name", bookmark.at("product_name") }, { "category", bookmark.at("category") }, { "amount_yen", rounded_or_null(body, "amount_yen") },
		{ "donated_at", donated_at.is_string() ? donated_at : Json(js::local_date(now)) },
		{ "expected_ship_start", text_or_null(body, "expected_ship_start") }, { "expected_ship_end", text_or_null(body, "expected_ship_end") },
		{ "source_url", bookmark.at("url") }, { "image_url", bookmark.at("image_url") }, { "memo", bookmark.at("memo") },
	});
}

Reply list(const GiftAppDeps& deps, const RequestContext& ctx) {
	std::optional<std::string> status = http::text_query(ctx, "status");
	if (status && !is_status(*status)) status.reset();
	return http::json_reply(Json::object({ { "bookmarks", deps.database.with([&](db::Database& db) { return list_bookmarks(db, status); }) } }));
}

Reply add(const GiftAppDeps& deps, const RequestContext& ctx) {
	const std::optional<Json> bookmark = read_bookmark(read_body(ctx));
	if (!bookmark) return refusal("url / product_name は必須", 400);
	return http::json_reply(Json::object({ { "ok", true }, { "bookmark", deps.database.with([&](db::Database& db) { return insert_bookmark(db, *bookmark); }) } }));
}

Reply convert(const GiftAppDeps& deps, db::Database& db, double id, const Json& body) {
	const Json bookmark = find_bookmark(db, id);
	if (bookmark.is_null()) return refusal("not found", 404);
	//続けて押されても、返礼品を増やさない。作った返礼品を消したあとなら、作り直す
	if (const Json& made = bookmark.at("converted_gift_id"); made.is_number()) {
		if (const Json gift = find_gift(db, made.as_number()); !gift.is_null()) {
			return http::json_reply(Json::object({ { "ok", true }, { "bookmark", update_bookmark(db, id, Json::object({ { "status", "donated" } })) }, { "gift", gift } }));
		}
	}
	const Json gift = insert_gift(db, gift_from(bookmark, body));
	if (const double amount = gift.at("amount_yen").as_number(); amount > 0) deps.record_donation(db, amount);
	const Json converted = update_bookmark(db, id, Json::object({ { "status", "donated" }, { "converted_gift_id", gift.at("id") } }));
	return http::json_reply(Json::object({ { "ok", true }, { "bookmark", converted }, { "gift", gift } }));
}

Reply edit(const GiftAppDeps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	const Json body = read_body(ctx);
	return deps.database.with([&](db::Database& db) {
		if (body.at("status") == Json("donated") && rounded_or_null(body, "amount_yen").is_number()) return convert(deps, db, id, body);
		//書かれていない項目は変えない。Node 版は、書かれていない memo を消し、status を書かないと必ず失敗する
		Json patch = Json::object();
		if (is_status(body.at("status").as_string())) patch.set("status", body.at("status"));
		if (body.at("memo").is_string()) patch.set("memo", body.at("memo"));
		const Json bookmark = update_bookmark(db, id, patch);
		return bookmark.is_null() ? refusal("not found", 404) : http::json_reply(Json::object({ { "ok", true }, { "bookmark", bookmark } }));
	});
}

Reply erase(const GiftAppDeps& deps, const RequestContext& ctx) {
	deps.database.with([id = http::number_param(ctx, "id")](db::Database& db) { delete_bookmark(db, id); });
	return http::json_reply(Json::object({ { "ok", true } }));
}

}

http::Routes bookmark_routes(const GiftAppDeps& deps) {
	const auto route = [&](const char* method, const char* path, Reply (*handler)(const GiftAppDeps&, const RequestContext&)) {
		return portus::RouteDef(method, path, [deps, handler](RequestContext& ctx) { return handler(deps, ctx); });
	};
	return {
		route("GET", "/api/bookmarks", list),
		route("POST", "/api/bookmarks", add),
		route("PATCH", "/api/bookmarks/{id}", edit),
		route("DELETE", "/api/bookmarks/{id}", erase),
	};
}

}
