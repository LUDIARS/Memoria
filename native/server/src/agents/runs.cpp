// Domain: ai-hub
#include "agents/runs.hpp"

#include <algorithm>
#include <exception>
#include <stdexcept>
#include <utility>

#include <memoria/shared/path_text.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "agents/assignment.hpp"
#include "agents/store.hpp"
#include "js/date_parse.hpp"
#include "js/text.hpp"
#include "settings/store.hpp"

namespace memoria::server::agents {

using portus::Json;

namespace {

constexpr std::size_t kMaxRunning = 8;
constexpr std::size_t kMaxSummaryUnits = 600;
constexpr std::size_t kSessionTitleUnits = 40;
constexpr std::int64_t kMsPerSecond = 1000;
constexpr std::int64_t kClockGraceSeconds = 2;		//時計のずれで、いま始めたものを見落とさないため

std::string now_text() {
	return js::iso_string(static_cast<double>(portus::now_ms()));
}

bool is_absolute(const std::string& path) {
#ifdef _WIN32
	if (path.starts_with('/') || path.starts_with('\\')) return true;
#endif
	return shared::path_from_utf8(path).is_absolute();
}

//"claude_code:claude-…"
std::string label_of(const std::string& agent, const std::string& model) {
	return model.empty() ? agent : agent + ":" + model;
}

//Concordia が起こすときの名前
std::string provider_of(const std::string& agent) {
	return agent == "codex" || agent == "gemini" ? agent : "claude";
}

}

Runs::Runs(RunDeps deps)
	: deps_(std::move(deps)), concordia_(deps_.env, deps_.stop), forwarder_(deps_.env, deps_.stop, deps_.log),
	  delegations_(deps_.delegation ? std::make_unique<Delegations>(DelegationDeps{ .database = deps_.database, .data_dir = deps_.data_dir, .record = deps_.record, .api = std::move(deps_.delegation), .log = deps_.log }) : nullptr) {}

Runs::~Runs() {
	stop();
}

std::size_t Runs::resume() {
	return delegations_ ? delegations_->resume() : 0;
}

void Runs::stop() {
	if (delegations_) delegations_->stop();
	std::map<std::int64_t, std::shared_ptr<Worker>> workers;
	{
		const std::lock_guard lock(mutex_);
		workers.swap(workers_);
	}
	for (auto& [id, worker] : workers) {
		if (worker->thread.joinable()) worker->thread.join();
	}
}

void Runs::require_room() {
	std::erase_if(workers_, [](auto& entry) {
		if (!entry.second->is_finished) return false;
		entry.second->thread.join();
		return true;
	});
	if (workers_.size() >= kMaxRunning) throw std::runtime_error("too many agent runs (max " + std::to_string(kMaxRunning) + ")");
}

void Runs::launch(std::int64_t id, bool is_local, std::function<void(const std::atomic<bool>&)> work) {
	const auto worker = std::make_shared<Worker>();
	worker->is_local = is_local;
	const std::lock_guard lock(mutex_);
	workers_[id] = worker;
	worker->thread = std::thread([worker = worker.get(), log = deps_.log, work = std::move(work)] {
		try {
			work(worker->is_cancelled);
		} catch (const std::exception& error) {
			log.error(std::string("[agent] run failed: ") + error.what());
		}
		worker->is_finished = true;
	});
}

Json Runs::start(const Json& task, const Json& project, const std::string& agent, const std::string& model) {
	if (runtime::is_stopped(deps_.stop)) throw runtime::Stopped{};
	const std::string chosen = deps_.database.with(settings::load).text("llm.task_runner");
	const std::string runner = portus::to_lower(portus::ecma_trim(chosen.empty() ? "local" : chosen));
	if (runner == "delegation") {
		if (!delegations_) throw std::runtime_error("Concordia への委託は、サービス間の接続 (MEMORIA_SERVICE_LINK) を開いてから使えます");
		return delegations_->start(task, project);
	}
	if (!is_agent(agent)) throw std::runtime_error("unsupported agent: " + agent);
	const std::string& path = project.at("path").as_string();
	if (!is_absolute(path)) throw std::runtime_error("project.path must be an absolute path");
	std::error_code error;
	if (!std::filesystem::exists(shared::path_from_utf8(path), error)) throw std::runtime_error("project.path does not exist: " + path);
	if (!runner.empty() && runner != "local" && runner != "concordia") throw std::runtime_error("unknown llm.task_runner: " + runner + " (expected 'local' or 'concordia')");
	{
		const std::lock_guard lock(mutex_);
		require_room();
	}
	const std::string wanted = model.empty() ? default_model(agent) : model;
	const auto make_job = [&](const std::string& used_model) {
		return std::make_shared<Job>(Job{ .id = 0, .task = task, .project = project, .agent = agent, .model = used_model, .prompt = prompt_of(task, project), .log = RunLog(deps_.data_dir) });
	};
	if (runner == "concordia") return start_in_concordia(make_job(wanted));
	const lapilli::process::EnvList env = deps_.environment();
	return start_local(make_job(resolve_model(agent, wanted, env)), env);
}

void Runs::open(Job& job, const char* mode) {
	job.id = deps_.database.with([&](db::Database& db) {
		return add_run(db, Json::object({
			{ "task_id", job.task.at("id") }, { "project_id", job.project.at("id") }, { "agent", job.agent }, { "model", job.model }, { "prompt", job.prompt },
			{ "log_path", job.log.name() }, { "mode", mode },
		}));
	});
}

void Runs::update(const Job& job, const Json& patch) {
	deps_.database.with([&](db::Database& db) { update_run(db, job.id, patch); });
}

Json Runs::row_of(const Job& job) {
	return deps_.database.with([&](db::Database& db) { return find_run(db, static_cast<double>(job.id)); });
}

void Runs::note(const std::string& kind, const std::string& content, Json metadata) {
	deps_.database.with([&](db::Database& db) {
		deps_.record(db, { .kind = kind, .occurred_at = now_text(), .source = std::nullopt, .ref_id = std::nullopt, .content = content, .metadata = std::move(metadata) });
	});
}

void Runs::fail(Job& job, const std::string& log_line, const std::string& summary) {
	job.log.write(log_line);
	update(job, Json::object({ { "status", "failed" }, { "finished_at", now_text() }, { "summary", js::slice_units(summary, kMaxSummaryUnits) } }));
}

//本体が終わるので打ち切った。もう誰も続きを書かないので、「進行中」のまま残さない
void Runs::interrupt(Job& job) {
	job.log.write("\n----- interrupted: Memoria is shutting down -----\n");
	update(job, Json::object({ { "status", "cancelled" }, { "finished_at", now_text() }, { "summary", "Memoria の終了で打ち切りました" } }));
}

Json Runs::start_local(std::shared_ptr<Job> job, const lapilli::process::EnvList& env) {
	open(*job, "local");
	const settings::Values settings = deps_.database.with(settings::load);
	const LaunchRequest request{
		.agent = job->agent, .binary = binary_of(job->agent, settings), .arguments = arguments_of(job->agent, job->model),
		.project_path = job->project.at("path").as_string(), .git_bash_path = settings.text("runtime.git_bash_path"), .env = env,
	};
	const std::string& title = job->task.at("title").as_string();
	job->log.write("# agent: " + job->agent + "\n# model: " + job->model + "\n# bin: " + request.binary
		+ "\n# args: " + Json(std::vector<Json>(request.arguments.begin(), request.arguments.end())).dump() + "\n# cwd: " + request.project_path
		+ "\n# started: " + now_text() + "\n# task: " + title + "\n\n----- prompt -----\n" + job->prompt + "\n----- output -----\n");

	std::shared_ptr<runtime::LiveProcess> process;
	std::string launch_failure;
	int launch_code = 0;
	try {
		process = std::make_shared<runtime::LiveProcess>(launch_spec(request));
	} catch (const runtime::LaunchError& error) {
		//起こせなかったことは、Node と同じく、始めたあとの出来事として残す
		launch_failure = error.what();
		launch_code = error.code();
	} catch (const std::exception& error) {
		fail(*job, std::string("\n----- spawn error -----\n") + error.what() + "\n", std::string("spawn failed: ") + error.what());
		return row_of(*job);
	}
	update(*job, Json::object({ { "status", "running" }, { "pid", process ? Json(process->pid()) : Json() } }));
	note("task_updated", "[AI実装開始] " + title + " (" + label_of(job->agent, job->model) + ")", Json::object({
		{ "agent_run_id", job->id }, { "agent", job->agent }, { "model", job->model }, { "project", job->project.at("name") },
	}));
	forwarder_.send({ "llm-request", "agent-dispatch:" + title, job->agent, job->model, job->prompt, std::nullopt });

	Json row = row_of(*job);
	launch(job->id, true, [this, job, process, launch_failure, launch_code, started = std::chrono::steady_clock::now()](const std::atomic<bool>& is_cancelled) {
		if (process) {
			follow(*job, *process, is_cancelled);
			return;
		}
		job->log.write("\n----- error -----\n" + launch_failure + "\n");
		finish(*job, { .exit_code = launch_code }, started);
	});
	return row;
}

void Runs::follow(Job& job, runtime::LiveProcess& process, const std::atomic<bool>& is_cancelled) {
	const auto started = std::chrono::steady_clock::now();
	const auto receive = [&](runtime::LiveProcess::Output kind, std::string_view text) {
		if (kind == runtime::LiveProcess::Output::error) job.log.write("[stderr] ");
		job.log.write(text);
	};
	const std::optional<int> exit_code = process.communicate(job.prompt, receive, [&] {
		return is_cancelled || runtime::is_stopped(deps_.stop) || std::chrono::steady_clock::now() - started >= deps_.patience;
	});
	if (!exit_code && !is_cancelled && runtime::is_stopped(deps_.stop)) interrupt(job);
	else finish(job, { .exit_code = exit_code, .is_cancelled = !exit_code && is_cancelled }, started);
}

void Runs::finish(Job& job, const Ending& ending, std::chrono::steady_clock::time_point started) {
	const std::string finished_at = now_text();
	const std::string summary = job.log.last_lines();
	const Json code = ending.exit_code ? Json(*ending.exit_code) : Json();
	job.log.write("\n----- finished -----\nexit: " + code.dump() + "\nat: " + finished_at + "\n");
	const bool is_done = ending.exit_code == 0;
	const char* status = is_done ? "done" : ending.is_cancelled ? "cancelled" : "failed";
	const char* heading = is_done ? "[AI実装完了] " : ending.is_cancelled ? "[AI実装中止] " : "[AI実装失敗] ";
	const std::string& title = job.task.at("title").as_string();
	update(job, Json::object({ { "status", status }, { "exit_code", code }, { "finished_at", finished_at }, { "summary", summary } }));
	note(is_done ? "task_done" : "task_updated", heading + title, Json::object({ { "agent_run_id", job.id }, { "exit_code", code } }));

	const std::string text = is_done ? (summary.empty() ? "exit=0" : summary) : "exit=" + code.dump() + " " + summary;
	const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
	forwarder_.send({ is_done ? "llm-response" : "llm-error", "agent-dispatch:" + title, job.agent, job.model, text, elapsed });
}

Json Runs::start_in_concordia(std::shared_ptr<Job> job) {
	open(*job, "concordia");
	const std::string& title = job->task.at("title").as_string();
	job->log.write("# mode: concordia\n# agent: " + job->agent + "\n# model: " + job->model + "\n# concordia: " + concordia_.base_url()
		+ "\n# cwd: " + job->project.at("path").as_string() + "\n# started: " + now_text() + "\n# task: " + title
		+ "\n\n----- prompt (will be injected) -----\n" + job->prompt + "\n----- events -----\n");
	note("task_updated", "[AI実装開始/Concordia] " + title + " (" + label_of(job->agent, job->model) + ")", Json::object({
		{ "agent_run_id", job->id }, { "agent", job->agent }, { "model", job->model }, { "project", job->project.at("name") }, { "mode", "concordia" },
	}));
	Json row = row_of(*job);
	launch(job->id, false, [this, job](const std::atomic<bool>&) {
		try {
			ask_concordia(*job);
		} catch (const runtime::Stopped&) {
			interrupt(*job);
		}
	});
	return row;
}

void Runs::ask_concordia(Job& job) {
	const auto stamp = [] { return "[" + now_text() + "] "; };
	const std::string provider = provider_of(job.agent);
	const std::string& path = job.project.at("path").as_string();
	const std::int64_t since = portus::now_ms() / kMsPerSecond - kClockGraceSeconds;
	job.log.write(stamp() + "spawn (" + concordia_.base_url() + ")\n");
	SpawnedSession spawned;
	try {
		const std::string title = "Memoria/" + job.project.at("name").as_string() + "/" + js::slice_units(job.task.at("title").as_string(), kSessionTitleUnits);
		spawned = concordia_.spawn(provider, path, title);
	} catch (const std::exception& error) {
		return fail(job, std::string("[spawn error] ") + error.what() + "\n", std::string("spawn failed: ") + error.what());
	}
	job.log.write("[spawn ok] id=" + spawned.id + " pid=" + spawned.pid.dump() + "\n");
	update(job, Json::object({ { "pid", spawned.pid } }));

	const std::optional<std::string> session = concordia_.wait_for_session(provider, path, since);
	if (!session) return fail(job, "[session not detected within 30s]\n", "concordia session not detected within 30s");
	job.log.write(stamp() + "session detected: " + *session + "\n");
	update(job, Json::object({ { "concordia_session_id", *session } }));

	try {
		concordia_.inject(*session, job.prompt);
	} catch (const std::exception& error) {
		return fail(job, std::string("[inject error] ") + error.what() + "\n", std::string("inject failed: ") + error.what());
	}
	job.log.write(stamp() + "inject ok — prompt delivered to " + *session + "\n"
		+ "# wt タブで進行を確認してください。 Memoria はここで監視を打ち切り、 status='running' を残します。\n");
	//端末のタブはこの先も長く続くので、終わりは見届けない
	update(job, Json::object({ { "status", "running" }, { "summary", "concordia session " + *session + " は wt タブで進行中" } }));
}

std::optional<std::string> Runs::cancel(std::int64_t run_id) {
	if (delegations_ && delegations_->cancel(run_id)) return std::nullopt;
	const std::lock_guard lock(mutex_);
	const auto found = workers_.find(run_id);
	if (found == workers_.end() || !found->second->is_local || found->second->is_finished) {
		return "not_running (concordia mode は wt タブで /exit してください)";
	}
	deps_.database.with([&](db::Database& db) { update_run(db, run_id, Json::object({ { "status", "cancelled" }, { "finished_at", now_text() } })); });
	found->second->is_cancelled = true;
	return std::nullopt;
}

bool Runs::is_running(double run_id) {
	const std::lock_guard lock(mutex_);
	return std::ranges::any_of(workers_, [&](const auto& entry) {
		return static_cast<double>(entry.first) == run_id && entry.second->is_local && !entry.second->is_finished;
	});
}

}
