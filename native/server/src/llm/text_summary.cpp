// Domain: ai-hub
#include "llm/text_summary.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include <memoria/shared/path_text.hpp>
#include <portus/json.hpp>
#include <portus/net.hpp>
#include <portus/text.hpp>
#include <portus/url.hpp>

#include "llm/chat_api.hpp"
#include "llm/run_cli.hpp"
#include "runtime/temp_dir.hpp"

namespace memoria::server::llm {

using lapilli::process::EnvList;
using lapilli::process::env_get;
using portus::Json;

namespace {

constexpr std::int64_t kWindowMs = 60'000;
constexpr std::size_t kMaxPromptUnits = 40'000;
constexpr int kMaxActive = 2;
constexpr std::size_t kMaxStartsPerWindow = 10;
constexpr int kMaxTimeoutMs = 180'000;
constexpr std::size_t kMaxOutputBytes = 1024 * 1024;
constexpr int kMaxTokens = 4096;
constexpr const char* kClaudeToken = "MEMORIA_SUMMARY_CLAUDE_TOKEN";
constexpr const char* kApiKey = "MEMORIA_SUMMARY_API_KEY";

std::string env_text(const EnvList& env, const char* name) {
	return env_get(env, name).value_or("");
}

std::string read_reply(const std::string& text) {
	const Json data = Json::parse(text);
	const auto& choices = data.at("choices").items();
	const Json message = choices.empty() ? Json() : choices.front().at("message");
	if (!message.at("tool_calls").items().empty()) throw std::runtime_error("summary API returned forbidden tool calls");
	const std::string& content = message.at("content").as_string();
	if (portus::ecma_trim(content).empty()) throw std::runtime_error("empty summary response");
	return content;
}

std::string summarize_with_api(const TextSummaryRequest& request, int timeout_ms, const EnvList& env, const runtime::StopFlag& stop) {
	const std::string api_key = env_text(env, kApiKey);
	if (request.provider == "openai" && api_key.empty()) throw std::runtime_error(std::string(kApiKey) + " is required");
	const std::string url = chat_completions_url(request.base_url);
	portus::Url parsed;
	if (!portus::parse_url(url, parsed) || (parsed.scheme != "http" && parsed.scheme != "https") || !parsed.userinfo.empty()) {
		throw std::runtime_error("invalid summary API URL");
	}
	portus::FetchRequest fetch;
	fetch.method = "POST";
	fetch.headers = { { "Content-Type", "application/json" } };
	if (!api_key.empty()) fetch.headers.emplace_back("Authorization", "Bearer " + api_key);
	fetch.body = Json::object({
		{ "model", request.model },
		{ "messages", Json::array({ Json::object({ { "role", "user" }, { "content", request.prompt } }) }) },
		{ "max_tokens", kMaxTokens },
	}).dump();
	fetch.timeout_ms = timeout_ms;
	fetch.max_response_bytes = kMaxOutputBytes;
	fetch.cancel = stop;
	try {
		const portus::FetchResponse response = portus::fetch(url, fetch);
		if (!response.ok()) throw std::runtime_error("summary API returned HTTP " + std::to_string(response.status));
		return read_reply(portus::utf8_decode_lossy(response.body));
	} catch (const portus::FetchCancelled&) {
		throw runtime::Stopped{};
	}
}

std::string summarize_with_claude(const TextSummaryRequest& request, int timeout_ms, const EnvList& env, const runtime::StopFlag& stop) {
	if (env_text(env, kClaudeToken).empty()) throw std::runtime_error(std::string(kClaudeToken) + " is required");
	const runtime::TempDir directory("memoria-summary-");
	return run_cli({
		.provider = Provider::claude,
		.bin = request.bin,
		.args = text_summary_args(request.model),
		.prompt = request.prompt,
		.timeout_ms = timeout_ms,
		.env = text_summary_environment(env, shared::utf8_from_path(directory.path())),
		.cwd = directory.path(),
		.max_output_bytes = kMaxOutputBytes,
		.stop = stop,
	});
}

}

std::vector<std::string> text_summary_args(const std::string& model) {
	return { "-p", "--model", model, "--tools", "", "--strict-mcp-config", "--mcp-config", R"({"mcpServers":{}})", "--setting-sources", "",
		"--settings", R"({"disableAllHooks":true})", "--no-session-persistence" };
}

EnvList text_summary_environment(const EnvList& source, const std::string& directory) {
	const std::string token = env_text(source, kClaudeToken);
	if (token.empty()) throw std::runtime_error(std::string(kClaudeToken) + " is required");
	EnvList env;
	//動かすのに要るものだけ。Windows では名前の大文字小文字を区別しないので、Path は PATH と重ねない
	for (const char* name : { "PATH", "Path", "SystemRoot", "WINDIR", "COMSPEC", "PATHEXT", "CLAUDE_CODE_GIT_BASH_PATH" }) {
		if (std::string value = env_text(source, name); !value.empty() && !env_get(env, name)) env.emplace_back(name, std::move(value));
	}
	for (const char* name : { "HOME", "USERPROFILE", "APPDATA", "LOCALAPPDATA", "TMP", "TEMP", "CLAUDE_CONFIG_DIR" }) env.emplace_back(name, directory);
	env.emplace_back("CLAUDE_CODE_OAUTH_TOKEN", token);
	return env;
}

void TextSummarizer::acquire(const std::string& prompt) {
	const std::lock_guard lock(mutex_);
	const std::int64_t now = now_();
	std::erase_if(starts_, [&](std::int64_t at) { return now - at >= kWindowMs; });
	if (portus::utf16_length(prompt) > kMaxPromptUnits) throw std::runtime_error("summary input exceeds 40000 characters");
	if (active_ >= kMaxActive || starts_.size() >= kMaxStartsPerWindow) throw BudgetExhausted("summary budget exhausted; retry later");
	++active_;
	starts_.push_back(now);
}

void TextSummarizer::release() {
	const std::lock_guard lock(mutex_);
	--active_;
}

std::string TextSummarizer::run(const TextSummaryRequest& request, const EnvList& env) {
	acquire(request.prompt);
	struct Slot {
		TextSummarizer& owner;
		~Slot() { owner.release(); }
	} const slot{ *this };
	const int timeout_ms = std::min(request.timeout_ms, kMaxTimeoutMs);
	const runtime::StopFlag& stop = request.stop ? request.stop : stop_;
	if (request.provider == "openai" || request.provider == "gamma") return summarize_with_api(request, timeout_ms, env, stop);
	if (request.provider == "claude") return summarize_with_claude(request, timeout_ms, env, stop);
	throw std::runtime_error("tool-less summary provider unsupported: " + request.provider);
}

}
