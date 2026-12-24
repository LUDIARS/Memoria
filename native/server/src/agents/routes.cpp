// Domain: ai-hub
#include "agents/routes.hpp"

#include <cmath>
#include <exception>
#include <optional>
#include <string>
#include <utility>

#include <portus/crypto.hpp>
#include <portus/text.hpp>

#include "agents/assignment.hpp"
#include "agents/run_log.hpp"
#include "agents/store.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "http/same_machine.hpp"
#include "js/coerce.hpp"

namespace memoria::server::agents {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr double kDefaultRuns = 100;
constexpr double kMaxRuns = 500;
constexpr double kDefaultTail = 64 * 1024;
constexpr const char* kDefaultAgent = "claude_code";

bool may_run_agents(const RequestContext& ctx, const EnvLookup& env) {
	if (http::is_direct_loopback(http::request_origin(ctx))) return true;
	const std::string expected = env("MEMORIA_AGENT_TOKEN").value_or("");
	const std::string offered = ctx.headers.combined("x-memoria-agent-token").value_or("");
	return !expected.empty() && !offered.empty() && portus::constant_time_equal(expected, offered);
}

Reply project_reply(const RouteDeps& deps, double id, int status = 200) {
	return http::json_reply(Json::object({ { "project", deps.database.with([&](db::Database& db) { return find_project(db, id); }) } }), status);
}

bool has_project(const RouteDeps& deps, double id) {
	return !deps.database.with([&](db::Database& db) { return find_project(db, id); }).is_null();
}

Json run_of(const RouteDeps& deps, double id) {
	return deps.database.with([&](db::Database& db) { return find_run(db, id); });
}

Reply projects(const RouteDeps& deps, const RequestContext&) {
	return http::json_reply(Json::object({ { "items", deps.database.with(list_projects) } }));
}

Reply create_project(const RouteDeps& deps, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const std::string name = js::trimmed(body.at("name"));
	const std::string path = js::trimmed(body.at("path"));
	if (name.empty()) return http::error_reply("name required", 400);
	if (path.empty()) return http::error_reply("path required", 400);
	const std::string& agent = body.at("default_agent").as_string();
	const std::int64_t id = deps.database.with([&](db::Database& db) {
		return add_project(db, name, path, body.at("rules").is_string() ? body.at("rules") : Json(), is_agent(agent) ? agent : kDefaultAgent);
	});
	return project_reply(deps, static_cast<double>(id), 201);
}

Reply change_project(const RouteDeps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	if (!has_project(deps, id)) return http::error_reply("not found", 404);
	const Json body = http::read_json_object(ctx);
	Json patch = Json::object();
	for (const char* key : { "name", "path" }) {
		if (body.at(key).is_string()) patch.set(key, portus::ecma_trim(body.at(key).as_string()));
	}
	const Json* rules = body.find("rules");
	if (rules && (rules->is_string() || rules->is_null())) patch.set("rules", *rules);
	if (is_agent(body.at("default_agent").as_string())) patch.set("default_agent", body.at("default_agent"));
	deps.database.with([&](db::Database& db) { update_project(db, id, patch); });
	return project_reply(deps, id);
}

Reply delete_project(const RouteDeps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	if (!has_project(deps, id)) return http::error_reply("not found", 404);
	deps.database.with([&](db::Database& db) { remove_project(db, id); });
	return http::json_reply(Json::object({ { "ok", true } }));
}

Reply start_run(const RouteDeps& deps, const RequestContext& ctx) {
	const Json task = deps.find_task(http::number_param(ctx, "id"));
	if (task.is_null()) return http::error_reply("task not found", 404);
	const Json body = http::read_json_object(ctx);
	const double project_id = js::to_number(body.find("project_id"));
	if (std::isnan(project_id) || project_id == 0) return http::error_reply("project_id required", 400);
	const Json project = deps.database.with([&](db::Database& db) { return find_project(db, project_id); });
	if (project.is_null()) return http::error_reply("project not found", 404);
	const std::string& asked = body.at("agent").as_string();
	const std::string usual = project.at("default_agent").as_string();
	const std::string agent = is_agent(asked) ? asked : usual.empty() ? kDefaultAgent : usual;
	const std::string model(portus::ecma_trim(body.at("model").as_string()));
	try {
		return http::json_reply(Json::object({ { "run", deps.runs.start(task, project, agent, model) } }), 201);
	} catch (const std::exception& error) {
		return http::error_reply(error.what(), 400);
	}
}

Reply runs(const RouteDeps& deps, const RequestContext& ctx) {
	const auto id_query = [&](const char* name) -> std::optional<double> {
		return http::text_query(ctx, name) ? std::optional(http::number_query(ctx, name, 0)) : std::nullopt;
	};
	double limit = http::js_min(http::number_query(ctx, "limit", kDefaultRuns), kMaxRuns);
	if (std::isnan(limit) || limit == 0) limit = kDefaultRuns;
	const RunFilter filter{ .task_id = id_query("task_id"), .project_id = id_query("project_id"), .limit = limit };
	return http::json_reply(Json::object({ { "items", deps.database.with([&](db::Database& db) { return list_runs(db, filter); }) } }));
}

Reply one_run(const RouteDeps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	const bool is_running = deps.runs.is_running(id);		//行より先に見る (終わったのに、途中の行を返さないため)
	const Json run = run_of(deps, id);
	if (run.is_null()) return http::error_reply("not found", 404);
	return http::json_reply(Json::object({ { "run", run }, { "running", is_running } }));
}

Reply run_log(const RouteDeps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	const bool is_running = deps.runs.is_running(id);
	const Json run = run_of(deps, id);
	if (run.is_null()) return http::error_reply("not found", 404);
	const std::string log = read_log(deps.data_dir, run.at("log_path").as_string(), http::number_query(ctx, "tail", kDefaultTail));
	return http::json_reply(Json::object({ { "run", run }, { "running", is_running }, { "log", log } }));
}

Reply cancel_run(const RouteDeps& deps, const RequestContext& ctx) {
	const Json run = run_of(deps, http::number_param(ctx, "id"));
	if (run.is_null()) return http::error_reply("not found", 404);
	const std::optional<std::string> problem = deps.runs.cancel(static_cast<std::int64_t>(run.at("id").as_number()));
	if (problem) return http::json_reply(Json::object({ { "ok", false }, { "error", *problem } }));
	return http::json_reply(Json::object({ { "ok", true } }));
}

}

http::Routes routes(const RouteDeps& deps) {
	using Handler = Reply (*)(const RouteDeps&, const RequestContext&);
	const auto route = [&deps](const char* method, const char* path, Handler handler) {
		return portus::RouteDef(method, path, [deps, handler](RequestContext& ctx) {
			if (may_run_agents(ctx, deps.env)) return handler(deps, ctx);
			return http::json_reply(Json::object({
				{ "error", "forbidden" }, { "detail", "agent API is loopback-only (set MEMORIA_AGENT_TOKEN for remote access)" },
			}), 403);
		});
	};
	return {
		route("GET", "/api/agent-projects", projects),
		route("POST", "/api/agent-projects", create_project),
		route("PATCH", "/api/agent-projects/{id}", change_project),
		route("DELETE", "/api/agent-projects/{id}", delete_project),
		route("POST", "/api/tasks/{id}/agent-run", start_run),
		route("GET", "/api/agent-runs", runs),
		route("GET", "/api/agent-runs/{id}", one_run),
		route("GET", "/api/agent-runs/{id}/log", run_log),
		route("POST", "/api/agent-runs/{id}/cancel", cancel_run),
	};
}

}
