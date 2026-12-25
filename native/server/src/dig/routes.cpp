// Domain: feed-ingestion
#include "dig/routes.hpp"

#include <cmath>
#include <memory>
#include <string>
#include <utility>

#include <portus/text.hpp>

#include "dig/prompt.hpp"
#include "dig/store.hpp"
#include "dig/theme.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/text.hpp"

namespace memoria::server::dig {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr std::size_t kMaxSavedUrls = 50;		//1 件ずつ取りに行くので、多いほど長く待たせる

constexpr std::size_t kMaxGivenThemeUnits = 60;

using Deps = std::shared_ptr<const RouteDeps>;

Reply items_reply(Json items) {
	return http::json_reply(Json::object({ { "items", std::move(items) } }));
}

std::optional<ReviewOrigin> review_origin(const Json& origin) {
	const Json& repo = origin.at("repo");
	const Json& date = origin.at("date");
	const Json& file = origin.at("file");
	if (origin.at("kind") != Json("review") || !repo.is_string() || !date.is_string() || !file.is_string() || !http::looks_like_date(date.as_string())) return std::nullopt;
	return ReviewOrigin{ repo.as_string(), date.as_string(), file.as_string() };
}

Json origin_view(const std::optional<ReviewOrigin>& origin) {
	if (!origin) return Json();
	return Json::object({ { "kind", "review" }, { "repo", origin->repo }, { "date", origin->date }, { "file", origin->file } });
}

Reply start(const Deps& deps, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const std::string& query = body.at("query").as_string();
	if (query.empty()) return http::error_reply("query required", 400);
	const Json& engine = body.at("search_engine");
	const std::string engine_name = engine.is_string() ? engine.as_string() : "default";
	std::optional<std::string> theme = js::slice_units(portus::ecma_trim(body.at("theme").as_string()), kMaxGivenThemeUnits);
	if (theme->empty()) theme = derive_theme(query);
	const std::optional<ReviewOrigin> origin = review_origin(body.at("origin"));

	const std::int64_t id = deps->database.with([&](db::Database& db) { return insert(db, query, theme, origin); });
	deps->enqueue(static_cast<double>(id), query, engine_name, theme);
	return http::json_reply(Json::object({
		{ "id", id }, { "queued", true }, { "theme", theme ? Json(*theme) : Json() }, { "search_engine", engine_name }, { "origin", origin_view(origin) },
	}));
}

Reply list_by_review(const Deps& deps, const RequestContext& ctx) {
	const ReviewOrigin origin = { http::text_query(ctx, "repo").value_or(""), http::text_query(ctx, "date").value_or(""), http::text_query(ctx, "file").value_or("") };
	if (origin.repo.empty() || origin.date.empty() || origin.file.empty()) return http::error_reply("repo / date / file required", 400);
	if (!http::looks_like_date(origin.date)) return http::error_reply("date YYYY-MM-DD", 400);
	return items_reply(deps->database.with([&](db::Database& db) { return list_for_review(db, origin); }));
}

Reply show(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	const Json session = deps->database.with([&](db::Database& db) { return find(db, id); });
	return session.is_null() ? http::error_reply("not found", 404) : http::json_reply(session);
}

Reply erase(const Deps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	if (!std::isfinite(id)) return http::error_reply("invalid id", 400);
	const bool is_removed = deps->database.with([&](db::Database& db) { return remove(db, id); });
	return is_removed ? http::json_reply(Json::object({ { "ok", true }, { "id", id } })) : http::error_reply("not found", 404);
}

Reply save_sources(const Deps& deps, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	if (!body.at("urls").is_array()) return http::error_reply("urls[] required", 400);
	if (body.at("urls").items().size() > kMaxSavedUrls) return http::error_reply("urls must be " + std::to_string(kMaxSavedUrls) + " or fewer", 400);
	return http::json_reply(Json::object({ { "results", deps->save_urls(body.at("urls")) } }));
}

}

http::Routes routes(RouteDeps route_deps) {
	const Deps deps = std::make_shared<const RouteDeps>(std::move(route_deps));
	const auto route = [&](const char* method, const char* path, Reply (*handler)(const Deps&, const RequestContext&)) {
		return portus::RouteDef(method, path, [deps, handler](RequestContext& ctx) { return handler(deps, ctx); });
	};
	return {
		route("POST", "/api/dig", start),
		route("GET", "/api/dig/by-review", list_by_review),
		route("GET", "/api/dig/engines", [](const Deps&, const RequestContext&) { return items_reply(search_engines()); }),
		route("GET", "/api/dig/themes", [](const Deps& own, const RequestContext&) { return items_reply(own->database.with(list_themes)); }),
		route("GET", "/api/dig", [](const Deps& own, const RequestContext& ctx) {
			return items_reply(own->database.with([theme = http::text_query(ctx, "theme")](db::Database& db) { return list(db, theme); }));
		}),
		route("GET", "/api/dig/{id}", show),
		route("DELETE", "/api/dig/{id}", erase),
		route("POST", "/api/dig/{id}/save", save_sources),
	};
}

}
