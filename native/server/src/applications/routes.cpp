// Domain: activity-tracking
#include "applications/routes.hpp"

#include <optional>
#include <stdexcept>
#include <string>

#include <portus/util.hpp>

#include "applications/store.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"

namespace memoria::server::applications {

using portus::Json;
using portus::Reply;
using portus::RequestContext;
using portus::RouteDef;

namespace {

//Node 版は、経路の変数をもう一度 decodeURIComponent に通す
std::string process_param(const RequestContext& ctx) {
	std::string name;
	if (!portus::percent_decode_strict(http::text_param(ctx, "processName"), name)) throw std::runtime_error("the process name cannot be decoded");
	return name;
}

Reply edit(const ApplicationDeps& deps, const RequestContext& ctx) {
	const std::string name = process_param(ctx);
	const Json body = http::read_json_object(ctx);
	return http::json_reply(Json::object({ { "application", deps.database.with([&](db::Database& db) {
		save_edit(db, name, body);
		return find(db, name);
	}) } }));
}

Reply classify_now(const ApplicationDeps& deps, const RequestContext& ctx) {
	const std::string name = process_param(ctx);
	deps.database.with([&](db::Database& db) { insert_pending(db, name); });
	const std::optional<std::string> error = classify_and_save(deps, { .name = name, .recent_titles = {} });
	Json reply = Json::object({ { "application", deps.database.with([&](db::Database& db) { return find(db, name); }) } });
	if (error) reply.set("error", *error);
	return http::json_reply(reply, error ? 502 : 200);
}

}

http::Routes routes(const ApplicationDeps& deps) {
	return {
		RouteDef("GET", "/api/activity/applications", [deps](RequestContext&) {
			return http::json_reply(Json::object({ { "items", deps.database.with(list) } }));
		}),
		RouteDef("PATCH", "/api/activity/applications/{processName}", [deps](RequestContext& ctx) { return edit(deps, ctx); }),
		RouteDef("POST", "/api/activity/applications/{processName}/classify-now", [deps](RequestContext& ctx) { return classify_now(deps, ctx); }),
	};
}

}
