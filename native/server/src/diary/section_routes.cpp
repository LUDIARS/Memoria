// Domain: memo-and-diary
#include "diary/section_routes.hpp"

#include <optional>
#include <string>
#include <utility>
#include <variant>

#include "diary/sections.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "http/same_machine.hpp"

namespace memoria::server::diary {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

struct Target {
	std::string date;
	std::string source;
};

Target target_of(const RequestContext& ctx) {
	return { http::text_param(ctx, "date"), http::text_param(ctx, "source") };
}

std::optional<Reply> refuse_name(const Target& target) {
	if (!http::looks_like_date(target.date)) return http::error_reply("invalid date", 400);
	if (!is_section_source(target.source)) return http::error_reply("invalid source", 400);
	return std::nullopt;
}

//ほかのサイトのページからの要求は、同じ端末からでも断る
std::optional<Reply> refuse_writer(const RequestContext& ctx) {
	const std::optional<std::string> site = ctx.headers.combined("sec-fetch-site");
	const bool is_own_page = !site || site->empty() || *site == "same-origin" || *site == "none";
	if (is_own_page && http::is_same_machine(ctx)) return std::nullopt;
	return http::error_reply("local_only", 403);
}

Reply list(db::SharedDatabase& database, const RequestContext& ctx) {
	const std::string date = http::text_param(ctx, "date");
	if (!http::looks_like_date(date)) return http::error_reply("invalid date", 400);
	return http::json_reply(Json::object({ { "date", date }, { "items", database.with([&](db::Database& db) { return list_sections(db, date); }) } }));
}

Reply show(db::SharedDatabase& database, const RequestContext& ctx) {
	const Target target = target_of(ctx);
	if (std::optional<Reply> refusal = refuse_name(target)) return std::move(*refusal);
	const Json section = database.with([&](db::Database& db) { return find_section(db, target.date, target.source); });
	return section.is_null() ? http::error_reply("not found", 404) : http::json_reply(section);
}

Reply put(db::SharedDatabase& database, const RequestContext& ctx) {
	if (std::optional<Reply> refusal = refuse_writer(ctx)) return std::move(*refusal);
	const Target target = target_of(ctx);
	if (std::optional<Reply> refusal = refuse_name(target)) return std::move(*refusal);
	const std::variant<Section, std::string> section = read_section(http::read_json_object(ctx));
	if (const auto* problem = std::get_if<std::string>(&section)) return http::error_reply(*problem, 400);
	return http::json_reply(database.with([&](db::Database& db) { return put_section(db, target.date, target.source, std::get<Section>(section)); }));
}

Reply erase(db::SharedDatabase& database, const RequestContext& ctx) {
	if (std::optional<Reply> refusal = refuse_writer(ctx)) return std::move(*refusal);
	const Target target = target_of(ctx);
	if (std::optional<Reply> refusal = refuse_name(target)) return std::move(*refusal);
	const bool removed = database.with([&](db::Database& db) { return remove_section(db, target.date, target.source); });
	return removed ? http::json_reply(Json::object({ { "ok", true } })) : http::error_reply("not found", 404);
}

}

http::Routes section_routes(db::SharedDatabase& database) {
	const auto route = [&database](const char* method, const char* path, Reply (*handler)(db::SharedDatabase&, const RequestContext&)) {
		return portus::RouteDef(method, path, [&database, handler](RequestContext& ctx) { return handler(database, ctx); });
	};
	return {
		route("GET", "/api/diary/{date}/sections", list),
		route("GET", "/api/diary/{date}/sections/{source}", show),
		route("PUT", "/api/diary/{date}/sections/{source}", put),
		route("DELETE", "/api/diary/{date}/sections/{source}", erase),
	};
}

}
