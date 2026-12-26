// Domain: ai-hub
#include "agents/routes.hpp"

#include <chrono>
#include <cmath>
#include <exception>
#include <optional>
#include <string>
#include <thread>
#include <utility>

#include <portus/crypto.hpp>
#include <portus/text.hpp>

#include "agents/assignment.hpp"
#include "agents/run_log.hpp"
#include "agents/store.hpp"
#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "http/same_machine.hpp"
#include "js/coerce.hpp"
#include "runtime/wait.hpp"

namespace memoria::server::agents {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr double kDefaultRuns = 100;
constexpr double kMaxRuns = 500;
constexpr double kDefaultTail = 64 * 1024;
constexpr const char* kDefaultAgent = "claude_code";
constexpr std::chrono::milliseconds kLookEvery{ 500 };
constexpr std::chrono::seconds kStopWait{ 5 };		//止めた作業が、止まりきるのを待つ
constexpr std::chrono::minutes kNearDeadline{ 1 };

//期限はチェーンのもので、委託は過ぎても続く。数の上限は、承認を待つ委託が何日も並ぶ分
const chains::Operation kRun{ .number = 0x1858, .root = "agent-run", .timeout_ms = 86'400'000, .lane = "agent-run", .max_running = 64, .is_same_machine_only = true, .is_durable = true };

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

//任せる中身。足りなければ chains::Refusal
struct Assignment {
	Json task;
	Json project;
	std::string agent;
	std::string model;
};

Assignment read_assignment(const RouteDeps& deps, const RequestContext& ctx, const Json& body) {
	Assignment out;
	out.task = deps.find_task(http::number_param(ctx, "id"));
	if (out.task.is_null()) throw chains::not_found("task not found");
	const double project_id = js::to_number(body.find("project_id"));
	if (std::isnan(project_id) || project_id == 0) throw chains::invalid_argument("project_id required");
	out.project = deps.database.with([&](db::Database& db) { return find_project(db, project_id); });
	if (out.project.is_null()) throw chains::not_found("project not found");
	const std::string& asked = body.at("agent").as_string();
	const std::string usual = out.project.at("default_agent").as_string();
	out.agent = is_agent(asked) ? asked : usual.empty() ? kDefaultAgent : usual;
	out.model = portus::ecma_trim(body.at("model").as_string());
	return out;
}

Reply start_run(const RouteDeps& deps, const RequestContext& ctx) {
	try {
		const Assignment assignment = read_assignment(deps, ctx, http::read_json_object(ctx));
		return http::json_reply(Json::object({ { "run", deps.runs.start(assignment.task, assignment.project, assignment.agent, assignment.model) } }), 201);
	} catch (const chains::Refusal& refusal) {
		return http::error_reply(refusal.what(), refusal.status());
	} catch (const std::exception& error) {
		return http::error_reply(error.what(), 400);
	}
}

//画面と、待っている人に見せる分。頼んだ文とログは入れない
Json brief(const Json& run) {
	Json out = Json::object();
	for (const char* key : { "id", "status", "mode", "exit_code", "summary", "finished_at" }) out.set(key, run.at(key));
	return out;
}

//Concordia に頼んで端末のタブで動いているものは、終わりを見届けられないので、頼み終えたところで終わりとみなす
bool is_settled(const Json& run) {
	const std::string& status = run.at("status").as_string();
	return status != "pending" && (status != "running" || run.at("mode").as_string() == "concordia");
}

//任せた作業を、終わるまで待つ。頼んだ人が取り消せば作業も止める。チェーンの期限が来ただけなら、作業は続ける
Json wait_for_run(const RouteDeps& deps, double id, const chains::Step& unit) {
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(kRun.timeout_ms) - kNearDeadline;
	try {
		for (;; runtime::wait_for(kLookEvery, unit.stop())) {
			if (Json run = run_of(deps, id); is_settled(run)) return run;
		}
	} catch (const runtime::Stopped&) {
		if (unit.is_cancelled() && std::chrono::steady_clock::now() < deadline && !deps.runs.cancel(static_cast<std::int64_t>(id))) {
			const auto patience = std::chrono::steady_clock::now() + kStopWait;
			while (!is_settled(run_of(deps, id)) && std::chrono::steady_clock::now() < patience) std::this_thread::sleep_for(kLookEvery);
		}
		throw;
	}
}

Json follow_run(const RouteDeps& deps, const Assignment& assignment, chains::Work& work, chains::Step& step) {
	step.plan({ .name = "prepare" });
	step.plan({ .name = "work", .after = "prepare" });
	const double id = step.run({ .name = "prepare", .failure = "launch-failed", .effect = portus::UnitEffect::committed }, [&](chains::Step& unit) {
		const Json run = deps.runs.start(assignment.task, assignment.project, assignment.agent, assignment.model);
		work.writes_to(js::to_string(run.at("id")));
		unit.result(Json::object({ { "run_id", run.at("id") }, { "mode", run.at("mode") } }));
		return run.at("id").as_number();
	});
	return step.run({ .name = "work", .after = "prepare", .effect = portus::UnitEffect::committed }, [&](chains::Step& unit) {
		const Json run = wait_for_run(deps, id, unit);
		const std::string& status = run.at("status").as_string();
		//変わったファイルは戻さない
		if (status == "failed" || status == "cancelled") throw chains::Failure("agent-" + status, false, run.at("summary").as_string(), portus::UnitEffect::unknown);
		unit.result(Json::object({ { "exit_code", run.at("exit_code") }, { "summary", run.at("summary") } }));
		return Json::object({ { "run", brief(run) } });
	});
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
	const auto plain = [&deps](const char* method, const char* path, Handler handler) {
		return portus::RouteDef(method, path, [deps, handler](RequestContext& ctx) { return handler(deps, ctx); });
	};
	http::Routes table{
		plain("GET", "/api/agent-projects", projects),
		plain("POST", "/api/agent-projects", create_project),
		plain("PATCH", "/api/agent-projects/{id}", change_project),
		plain("DELETE", "/api/agent-projects/{id}", delete_project),
		chains::with_chain(plain("POST", "/api/tasks/{id}/agent-run", start_run), kRun, [deps](const RequestContext& ctx, const Json& params) {
			return chains::Order{ "", [deps, assignment = read_assignment(deps, ctx, params)](const chains::WorkPtr& work) {
				deps.chains.run_in_background(work, [deps, assignment, work = work.get()](chains::Step& step) { return follow_run(deps, assignment, *work, step); });
			} };
		}, deps.chains),
		plain("GET", "/api/agent-runs", runs),
		plain("GET", "/api/agent-runs/{id}", one_run),
		plain("GET", "/api/agent-runs/{id}/log", run_log),
		plain("POST", "/api/agent-runs/{id}/cancel", cancel_run),
	};
	for (portus::RouteDef& route : table) {
		route.handler = [env = deps.env, inner = std::move(route.handler)](RequestContext& ctx) {
			if (may_run_agents(ctx, env)) return inner(ctx);
			return http::json_reply(Json::object({
				{ "error", "forbidden" }, { "detail", "agent API is loopback-only (set MEMORIA_AGENT_TOKEN for remote access)" },
			}), 403);
		};
	}
	return table;
}

}
