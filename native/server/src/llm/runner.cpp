// Domain: ai-hub
#include "llm/runner.hpp"

#include <chrono>
#include <exception>
#include <stdexcept>
#include <utility>

#include <lapilli/one_shot.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "llm/chat_api.hpp"
#include "llm/run_cli.hpp"

namespace memoria::server::llm {

using lapilli::process::EnvList;

namespace {

//考えてから答えるモデルは、少ないと考えるだけで使い切って返事が空になる
constexpr int kGammaMaxTokens = 4096;
constexpr const char* kSummaryDefaultModel = "haiku";
constexpr const char* kGitBashEnv = "CLAUDE_CODE_GIT_BASH_PATH";
constexpr const char* kNoMcpServers = R"({"mcpServers":{}})";

//役割名 (sonnet・sol など) を、Concordia の表でいまのモデル名に直す
std::string resolve_model(Provider provider, const std::string& model, const EnvList& env) {
	if (provider == Provider::claude) return lapilli::one_shot::resolve_model(model, lapilli::one_shot::Provider::claude, env);
	if (provider == Provider::codex) return lapilli::one_shot::resolve_model(model, lapilli::one_shot::Provider::codex, env);
	if (provider == Provider::openai && portus::ecma_trim(model).empty()) throw std::runtime_error("OpenAI API model is not configured (llm.openai.model)");
	return model;
}

//設定で選ばれた LLM。繋ぐのに要るものが無ければ Claude に頼む
Provider usable_provider(const Config& config, const std::string& name) {
	const std::optional<Provider> chosen = find_provider(name);
	if (!chosen) throw std::runtime_error("unknown provider: " + name);
	if (chosen == Provider::openai && config.openai_api_key.empty()) return Provider::claude;
	return *chosen;
}

std::string default_model(const Config& config, Provider provider, Task task) {
	if (provider == Provider::gamma) return config.gamma_model;
	if (provider == Provider::openai) return config.openai_model;
	if (provider == Provider::claude && !info(task).claude_model.empty()) return std::string(info(task).claude_model);
	return std::string(info(provider).default_model);
}

const std::string& bin_of(const Config& config, Provider provider) {
	if (provider == Provider::codex) return config.codex_bin;
	return provider == Provider::gemini ? config.gemini_bin : config.claude_bin;
}

std::string joined(const std::vector<std::string>& items) {
	std::string out;
	for (const std::string& item : items) out += (out.empty() ? "" : ",") + item;
	return out;
}

//ここを通る仕事は、どれもファイルを書かない
std::vector<std::string> codex_args(const std::string& model) {
	std::vector<std::string> args = { "exec", "--json", "--color", "never", "--ask-for-approval", "never", "--sandbox", "read-only" };
	if (!model.empty()) args.insert(args.end(), { "--model", model });
	args.push_back("-");
	return args;
}

std::vector<std::string> cli_args(Provider provider, const std::string& model, const std::vector<std::string>& tools) {
	if (provider == Provider::codex) return codex_args(model);
	std::vector<std::string> args = { "-p" };
	if (!model.empty()) args.insert(args.end(), { "--model", model });
	if (info(provider).supports_tools) {
		args.insert(args.end(), { "--tools", joined(tools), "--strict-mcp-config", "--mcp-config", kNoMcpServers });
		if (!tools.empty()) args.insert(args.end(), { "--allowedTools", joined(tools) });
	}
	return args;
}

void set_env(EnvList& env, const char* name, const std::string& value) {
	std::erase_if(env, [&](const auto& entry) { return portus::to_lower(entry.first) == portus::to_lower(name); });
	env.emplace_back(name, value);
}

}

Runner::Runner(RunnerOptions options)
	: options_(std::move(options)),
	  summarizer_(options_.stop, portus::now_ms),
	  forwarder_([env = options_.environment()](const char* name) { return lapilli::process::env_get(env, name); }, options_.stop, options_.log) {}

std::string Runner::run(const Request& request) {
	const Config config = options_.config();
	EnvList env = options_.environment();
	if (request.task == Task::summarize) return summarize(request, config, env);

	const TaskChoice& choice = config.tasks.at(request.task);
	const Provider provider = usable_provider(config, choice.provider);
	if (info(provider).kind == ProviderKind::none) return "";
	const std::string model = resolve_model(provider, choice.model.empty() ? default_model(config, provider, request.task) : choice.model, env);

	const auto started = std::chrono::steady_clock::now();
	const auto forward = [&](std::string_view kind, std::string_view text, bool is_finished) {
		std::optional<long long> duration;
		if (is_finished) duration = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
		forwarder_.send({ kind, info(request.task).name, info(provider).name, model, text, duration });
	};
	forward("llm-request", request.prompt, false);
	try {
		std::string reply = dispatch(request, config, provider, model, std::move(env));
		forward("llm-response", reply, true);
		return reply;
	} catch (const std::exception& error) {
		forward("llm-error", error.what(), true);
		throw;
	}
}

std::string Runner::summarize(const Request& request, const Config& config, const EnvList& env) {
	const TaskChoice& choice = config.tasks.at(Task::summarize);
	const std::optional<Provider> provider = find_provider(choice.provider);
	const bool is_gamma = provider == Provider::gamma;
	std::string model = choice.model;
	if (model.empty()) model = is_gamma ? config.gamma_model : provider == Provider::openai ? config.openai_model : kSummaryDefaultModel;
	if (provider == Provider::claude || provider == Provider::openai) model = resolve_model(*provider, model, env);
	return summarizer_.run({
		.provider = choice.provider,
		.model = model,
		.bin = config.claude_bin,
		.base_url = is_gamma ? config.gamma_base_url : options_.openai_base_url,
		.prompt = request.prompt,
		.timeout_ms = request.timeout_ms,
		.stop = request.stop,
	}, env);
}

std::string Runner::dispatch(const Request& request, const Config& config, Provider provider, const std::string& model, EnvList env) const {
	const runtime::StopFlag& stop = request.stop ? request.stop : options_.stop;
	if (provider == Provider::openai || provider == Provider::gamma) {
		const bool is_gamma = provider == Provider::gamma;
		return call_chat_api({
			.label = is_gamma ? "Gamma" : "OpenAI",
			.base_url = is_gamma ? config.gamma_base_url : options_.openai_base_url,
			.api_key = is_gamma ? config.gamma_api_key : config.openai_api_key,
			.model = model,
			.prompt = request.prompt,
			.max_tokens = is_gamma ? std::optional<int>(kGammaMaxTokens) : std::nullopt,
			.timeout_ms = request.timeout_ms,
			.stop = stop,
		});
	}
	if (provider == Provider::claude && !config.git_bash_path.empty()) set_env(env, kGitBashEnv, config.git_bash_path);
	return run_cli({
		.provider = provider,
		.bin = bin_of(config, provider),
		.args = cli_args(provider, model, request.tools),
		.prompt = request.prompt,
		.timeout_ms = request.timeout_ms,
		.env = std::move(env),
		.cwd = std::nullopt,
		.max_output_bytes = std::nullopt,
		.stop = stop,
	});
}

}
