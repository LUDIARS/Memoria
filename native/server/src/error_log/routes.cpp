// Domain: error-log
#include "error_log/routes.hpp"

#include <exception>
#include <string>
#include <utility>

#include <portus/util.hpp>

#include "http/reply.hpp"
#include "http/request_path.hpp"
#include "http/same_machine.hpp"

namespace memoria::server::error_log {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr const char* kPath = "/api/error-log";

Json to_json(const Entry& entry) {
	return Json::object({
		{ "id", entry.id }, { "occurred_at", entry.occurred_at }, { "method", entry.method }, { "path", entry.path }, { "status", entry.status },
	});
}

Reply list_entries(Store& store, const RequestContext& ctx) {
	if (!http::is_same_machine(ctx)) return http::error_reply("local_only", 403);
	Json items = Json::array();
	for (const Entry& entry : store.list()) items.push_back(to_json(entry));
	Reply reply = http::json_reply(Json::object({ { "items", std::move(items) } }));
	http::set_header(reply, "cache-control", "no-store");
	return reply;
}

}

http::Routes routes(Store& store) {
	return { portus::RouteDef("GET", kPath, [&store](RequestContext& ctx) { return list_entries(store, ctx); }) };
}

void record_failure(Store& store, const std::string& method, std::string_view path, int status, const portus::Logger& log) {
	if (status < 400 || path == kPath) return;
	try {
		store.record(method, http::display_path(path), status, portus::iso_time(portus::now_ms()));
	} catch (const std::exception& error) {
		//記録のために元の要求を二重に失敗させない
		log.warn(std::string("could not record the HTTP failure: ") + error.what());
	}
}

portus::Middleware capture_failures(Store& store) {
	return [&store](RequestContext& ctx, const portus::Next& next) {
		Reply reply = next();
		if (!ctx.state.at(kAlreadyRecorded).as_bool()) record_failure(store, ctx.method, ctx.path, reply.status, ctx.log);
		return reply;
	};
}

}
