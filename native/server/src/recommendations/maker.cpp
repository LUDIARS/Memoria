// Domain: daily-briefing
#include "recommendations/maker.hpp"

#include <cstddef>
#include <exception>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <portus/text.hpp>

#include "chains/side_by_side.hpp"
#include "recommendations/analysts.hpp"
#include "recommendations/store.hpp"
#include "recommendations/synthesis.hpp"

namespace memoria::server::recommendations {

using portus::Json;

namespace {

constexpr int kTimeoutMs = 3'000'000;
constexpr const char* kDefaultAgentModel = "sonnet";
constexpr const char* kDefaultSynthesisModel = "opus[1m]";
constexpr const char* kWithdrawn = "取り消しました";
constexpr const char* kLlmFailed = "llm-failed";

const chains::Part kAnalyses{ .name = "analyses" };
const chains::Part kSynthesis{ .name = "synthesis", .failure = kLlmFailed, .after = "analyses", .effect = portus::UnitEffect::committed };

//全員に同時に聞く。失敗した人がいても、ほかの人は続ける
std::vector<Finding> ask_all(llm::Runner& llm, const std::vector<Assignment>& assignments, chains::Step& step) {
	std::vector<Finding> findings;
	for (const Assignment& assignment : assignments) {
		step.plan({ .name = "analyst", .key = std::string(assignment.kind->name), .is_required = false });
		findings.push_back({ .kind = assignment.kind, .input_summary = assignment.input_summary, .output = {}, .error = {} });
	}
	chains::side_by_side(assignments.size(), assignments.size(), [&](std::size_t i) {
		findings[i].error = step.attempt({ .name = "analyst", .key = std::string(assignments[i].kind->name), .failure = kLlmFailed }, [&](chains::Step& unit) {
			findings[i].output = llm.run({ .task = llm::Task::recommendation_agent, .prompt = assignments[i].prompt, .tools = {}, .timeout_ms = kTimeoutMs, .stop = unit.stop() });
			unit.result(Json::object({ { "input_summary", assignments[i].input_summary }, { "characters", portus::utf16_length(findings[i].output) } }));
		});
	});
	return findings;
}

Json log_of(const std::vector<Finding>& findings, const std::string& synthesis) {
	Json agents = Json::array();
	for (const Finding& finding : findings) {
		Json agent = Json::object({ { "kind", finding.kind->name }, { "label", finding.kind->label }, { "input_summary", finding.input_summary }, { "output", finding.output } });
		if (finding.error) agent.set("error", *finding.error);
		agents.push_back(std::move(agent));
	}
	return Json::object({ { "agents", std::move(agents) }, { "synthesis", Json::object({ { "input_agent_count", findings.size() }, { "output", synthesis } }) } });
}

std::string model_of(const llm::Config& config, llm::Task task, const char* fallback) {
	const std::string& model = config.tasks.at(task).model;
	return model.empty() ? fallback : model;
}

}

Maker::Maker(MakerDeps deps) : deps_(std::move(deps)), workers_(kMaxRuns, kMaxRuns) {}

bool Maker::start(bool replace) {
	chains::WorkPtr work;
	const std::optional<std::int64_t> id = deps_.runs.start(replace, [&](std::int64_t run) {
		work = deps_.chains.open(kLane, kNewest);
		work->writes_to(std::to_string(run));
		return work->stopper();
	});
	if (id) launch(*id, work);
	return id.has_value();
}

void Maker::start(bool replace, const chains::WorkPtr& work) {
	const std::optional<std::int64_t> id = deps_.runs.start(replace, [&](std::int64_t run) {
		work->writes_to(std::to_string(run));
		return work->stopper();
	});
	if (id) return launch(*id, work);
	deps_.chains.run_in_background(work, [](chains::Step&) -> Json { throw chains::Failure("busy", true, "おすすめを作っている途中です"); });
}

void Maker::launch(std::int64_t id, const chains::WorkPtr& work) {
	const bool is_accepted = workers_.submit([this, id, work] {
		try {
			work->run([&](chains::Step& step) {
				const Json items = make(id, step);
				return Json::object({ { "run_id", id }, { "result_count", items.items().size() } });
			});
		} catch (const std::exception&) {
			//理由は行に残した
		} catch (const runtime::Stopped&) {
			//始まる前に取り消された分も、ここで行に書く。本体が終わるときの行は途中のまま残り、次の起動で失敗にする
			if (work->is_cancelled()) deps_.runs.withdraw(id, kWithdrawn);
		}
	});
	if (!is_accepted) deps_.runs.fail(id, "取り消した回がまだ動いているので、始められません");
}

Json Maker::make_now() {
	Json items;
	(void)deps_.chains.run_here(kLane, kNewest, [&](chains::Step& step) {
		items = make_now(step);
		return Json::object({ { "result_count", items.items().size() } });
	});
	return items;
}

Json Maker::make_now(chains::Step& step) {
	const std::optional<std::int64_t> id = deps_.runs.start(true, [&](std::int64_t) { return step.stopper(); });
	return make(id.value(), step);
}

//終わりを行に書く
Json Maker::make(std::int64_t id, chains::Step& step) {
	try {
		Json items = make_in_units(id, step);
		deps_.runs.finished(id);
		return items;
	} catch (const std::exception& error) {
		deps_.runs.fail(id, error.what());
		throw;
	} catch (const runtime::Stopped&) {
		if (step.is_cancelled()) deps_.runs.withdraw(id, kWithdrawn);
		//行は、替わらせた側が書いた
		else if (!deps_.runs.is_current(id)) throw chains::Failure("superseded", true, "ほかの頼みで取り消されました");
		throw;
	}
}

Json Maker::make_in_units(std::int64_t id, chains::Step& step) {
	const llm::Config config = deps_.config();
	step.plan(kAnalyses);
	step.plan(kSynthesis);
	const std::vector<Finding> findings = step.run(kAnalyses, [&](chains::Step& unit) { return ask_all(deps_.llm, deps_.database.with(assignments), unit); });
	return step.run(kSynthesis, [&](chains::Step& unit) {
		const Json not_useful = deps_.database.with(list_not_useful);
		const std::string reply = deps_.llm.run({
			.task = llm::Task::recommendation_synthesize, .prompt = synthesis_prompt(findings, not_useful), .tools = {}, .timeout_ms = kTimeoutMs, .stop = unit.stop(),
		});
		Outcome outcome = {
			.items = read_recommendations(reply, not_useful), .log = log_of(findings, reply),
			.agent_model = model_of(config, llm::Task::recommendation_agent, kDefaultAgentModel),
			.synthesis_model = model_of(config, llm::Task::recommendation_synthesize, kDefaultSynthesisModel),
		};
		deps_.database.with([&](db::Database& db) { complete_run(db, id, outcome); });
		unit.result(Json::object({ { "items", outcome.items.items().size() } }));
		return std::move(outcome.items);
	});
}

}
