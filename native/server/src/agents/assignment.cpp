// Domain: ai-hub
#include "agents/assignment.hpp"

#include <algorithm>
#include <array>

#include <lapilli/one_shot.hpp>
#include <memoria/shared/path_text.hpp>
#include <portus/text.hpp>

#include "js/coerce.hpp"

namespace memoria::server::agents {

using portus::Json;

namespace {

namespace one_shot = lapilli::one_shot;

struct Agent {
	std::string_view name;
	const char* binary;
	const char* binary_setting;
	const char* default_model;
};

constexpr std::array<Agent, 3> kAgents = { {
	{ "claude_code", "claude", "llm.bin.claude", "sonnet" },
	{ "codex", "codex", "llm.bin.codex", "sol" },
	{ "gemini", "gemini", "llm.bin.gemini", "gemini-2.5-flash" },
} };
constexpr const char* kGitBashVariable = "CLAUDE_CODE_GIT_BASH_PATH";
#ifdef _WIN32
constexpr int kNotFoundCode = -4058;
#else
constexpr int kNotFoundCode = -2;
#endif

const Agent& agent_of(std::string_view name) {
	const auto found = std::ranges::find(kAgents, name, &Agent::name);
	return found == kAgents.end() ? kAgents.front() : *found;
}

}

bool is_agent(std::string_view name) {
	return std::ranges::find(kAgents, name, &Agent::name) != kAgents.end();
}

std::string binary_of(std::string_view agent, const settings::Values& settings) {
	const std::string chosen = settings.text(agent_of(agent).binary_setting);
	return chosen.empty() ? agent_of(agent).binary : chosen;
}

std::string default_model(std::string_view agent) {
	return agent_of(agent).default_model;
}

std::string resolve_model(std::string_view agent, const std::string& model, const lapilli::process::EnvList& env) {
	if (agent == "gemini") return model;
	return one_shot::resolve_model(model, agent == "codex" ? one_shot::Provider::codex : one_shot::Provider::claude, env);
}

std::vector<std::string> arguments_of(std::string_view agent, const std::string& model) {
	if (agent == "codex") return { "exec", "--json", "--color", "never", "--ask-for-approval", "never", "--sandbox", "workspace-write", "--model", model, "-" };
	if (agent == "gemini") return { "-m", model, "-p" };
	return { "-p", "--dangerously-skip-permissions", "--model", model };
}

std::string prompt_of(const Json& task, const Json& project) {
	std::string text = "あなたはこのプロジェクトのコードを 1 ショットで実装するエージェントです。\n"
		"止まらず最後まで実装し、完了したらサマリを 1 行出力して終了してください。\n\n"
		"## プロジェクト: " + project.at("name").as_string() + "\nパス: " + project.at("path").as_string() + "\n\n";
	const std::string_view rules = portus::ecma_trim(project.at("rules").as_string());
	if (!rules.empty()) text += "## ルール\n" + std::string(rules) + "\n\n";
	text += "## タスク\nタイトル: " + task.at("title").as_string() + "\n";
	if (js::truthy(task.at("due_at"))) text += "期日: " + js::to_string(task.at("due_at")) + "\n";
	text += "\n";
	if (js::truthy(task.at("details"))) text += "## 詳細\n" + js::to_string(task.at("details")) + "\n\n";
	return text + "## 実行ガイド\n"
		"- 不明点があればまずコードを読んで判断する (質問せず先に進む)\n"
		"- ローカルテスト・型チェック・lint があれば実行する\n"
		"- 完了時にやった作業の要約を 3〜5 行で出力する";
}

runtime::LaunchSpec launch_spec(const LaunchRequest& request) {
	runtime::LaunchSpec spec;
	spec.cwd = shared::path_from_utf8(request.project_path);
	spec.env = request.env;
	if (request.agent == "gemini") {
		spec.argv = { request.binary };
		spec.argv.insert(spec.argv.end(), request.arguments.begin(), request.arguments.end());
		return spec;
	}
	if (request.agent == "claude_code" && !request.git_bash_path.empty()) {
		std::erase_if(spec.env, [](const auto& entry) { return entry.first == kGitBashVariable; });
		spec.env.emplace_back(kGitBashVariable, request.git_bash_path);
	}
	one_shot::PrepareOptions options;
	options.policy = one_shot::Policy::allow_node_entry;		//npm で入れた CLI も Node 版と同じに動かす
	options.env = spec.env;
	try {
		one_shot::Launch launch = one_shot::prepare(request.binary, request.arguments, options);
		spec.argv = { launch.file };
		spec.argv.insert(spec.argv.end(), launch.args.begin(), launch.args.end());
		spec.env = std::move(launch.env);
	} catch (const one_shot::ResolutionError& error) {
		if (error.kind() == one_shot::ResolutionErrorKind::not_found) throw runtime::LaunchError(request.binary, "ENOENT", kNotFoundCode);
		throw;
	}
	return spec;
}

}
