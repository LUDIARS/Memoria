// Domain: activity-tracking
#include "applications/routes.hpp"

#include <exception>
#include <stdexcept>
#include <string>

#include <portus/util.hpp>

#include "applications/store.hpp"
#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::applications {

using portus::Json;
using portus::Reply;
using portus::RequestContext;
using portus::RouteDef;

namespace {

const chains::Operation kClassify{ .number = 0x1037, .root = "application-classify", .timeout_ms = 70'000, .lane = kApplicationLane, .max_running = 2, .is_same_machine_only = true, .is_durable = true };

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

Reply classify_and_wait(const ApplicationDeps& deps, const RequestContext& ctx) {
	const std::string name = process_param(ctx);
	try {
		return http::json_reply(Json::object({ { "application", classify_now(deps, name) } }));
	} catch (const runtime::Stopped&) {
		return http::error_reply("stopping", 503);
	} catch (const std::exception& error) {
		return http::json_reply(Json::object({ { "application", deps.database.with([&](db::Database& db) { return find(db, name); }) }, { "error", error.what() } }), 502);
	}
}

chains::Order classification(const ApplicationDeps& deps, const RequestContext& ctx) {
	std::string name;
	try {
		name = process_param(ctx);
	} catch (const std::exception& error) {
		throw chains::invalid_argument(error.what());
	}
	return { name, [deps, name](const chains::WorkPtr& work) { start_classification(deps, name, work); } };
}

}

http::Routes routes(const ApplicationDeps& deps) {
	return {
		RouteDef("GET", "/api/activity/applications", [deps](RequestContext&) {
			return http::json_reply(Json::object({ { "items", deps.database.with(list) } }));
		}),
		RouteDef("PATCH", "/api/activity/applications/{processName}", [deps](RequestContext& ctx) { return edit(deps, ctx); }),
		chains::with_chain({ "POST", "/api/activity/applications/{processName}/classify-now", [deps](RequestContext& ctx) { return classify_and_wait(deps, ctx); } }, kClassify,
			[deps](const RequestContext& ctx, const Json&) { return classification(deps, ctx); }, deps.chains),
	};
}

}
