// Domain: daily-briefing
#include "recommendations/maker.hpp"

#include <cstddef>
#include <exception>
#include <future>
#include <string>
#include <utility>
#include <vector>

#include "recommendations/analysts.hpp"
#include "recommendations/store.hpp"
#include "recommendations/synthesis.hpp"

namespace memoria::server::recommendations {

using portus::Json;

namespace {

constexpr int kTimeoutMs = 3'000'000;
constexpr std::size_t kMaxRuns = 4;
constexpr const char* kDefaultAgentModel = "sonnet";
constexpr const char* kDefaultSynthesisModel = "opus[1m]";

Finding ask(llm::Runner& llm, const Assignment& assignment, const runtime::StopFlag& should_stop) {
	Finding finding = { .kind = assignment.kind, .input_summary = assignment.input_summary, .output = {}, .error = {} };
	try {
		finding.output = llm.run({ .task = llm::Task::recommendation_agent, .prompt = assignment.prompt, .tools = {}, .timeout_ms = kTimeoutMs, .stop = should_stop });
	} catch (const std::exception& error) {
		finding.error = error.what();
	}
	return finding;
}

//should_stop での打ち切り (runtime::Stopped) は、そのまま外へ出る
std::vector<Finding> ask_all(llm::Runner& llm, const std::vector<Assignment>& assignments, const runtime::StopFlag& should_stop) {
	std::vector<std::future<Finding>> replies;
	for (const Assignment& assignment : assignments) replies.push_back(std::async(std::launch::async, [&llm, &assignment, &should_stop] { return ask(llm, assignment, should_stop); }));
	std::vector<Finding> findings;
	for (std::future<Finding>& reply : replies) findings.push_back(reply.get());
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

void Maker::launch(Runs& runs, std::int64_t id, const runtime::StopFlag& should_stop) {
	if (!workers_.submit([this, &runs, id, should_stop] { make(runs, id, should_stop); })) runs.fail(id, "取り消した回がまだ動いているので、始められません");
}

void Maker::make(Runs& runs, std::int64_t id, const runtime::StopFlag& should_stop) {
	try {
		const llm::Config config = deps_.config();
		const std::vector<Finding> findings = ask_all(deps_.llm, deps_.database.with(assignments), should_stop);
		const Json not_useful = deps_.database.with(list_not_useful);
		const std::string reply = deps_.llm.run({
			.task = llm::Task::recommendation_synthesize, .prompt = synthesis_prompt(findings, not_useful), .tools = {}, .timeout_ms = kTimeoutMs, .stop = should_stop,
		});
		const Outcome outcome = {
			.items = read_recommendations(reply, not_useful), .log = log_of(findings, reply),
			.agent_model = model_of(config, llm::Task::recommendation_agent, kDefaultAgentModel),
			.synthesis_model = model_of(config, llm::Task::recommendation_synthesize, kDefaultSynthesisModel),
		};
		deps_.database.with([&](db::Database& db) { complete_run(db, id, outcome); });
		runs.finished(id);
	} catch (const std::exception& error) {
		runs.fail(id, error.what());
	} catch (const runtime::Stopped&) {
		//取り消した回の行は、取り消した側が書いた。本体が終わるときの行は途中のまま残り、次の起動で失敗にする
	}
}

}
