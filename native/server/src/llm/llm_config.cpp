// Domain: ai-hub
#include "llm/llm_config.hpp"

#include <optional>

#include "js/coerce.hpp"

namespace memoria::server::llm {

using portus::Json;

namespace {

constexpr const char* kMasked = "***";
constexpr const char* kGammaDefaultBaseUrl = "http://localhost:11434/v1";
constexpr const char* kOpenAiKey = "llm.openai.api_key";
constexpr const char* kGammaKey = "llm.gamma.api_key";

struct TextField {
	const char* name;	//API での名前
	const char* key;	//app_settings での名前
};
constexpr TextField kTextFields[] = {
	{ "openai_api_key", kOpenAiKey },
	{ "openai_model", "llm.openai.model" },
	{ "gamma_base_url", "llm.gamma.base_url" },
	{ "gamma_api_key", kGammaKey },
	{ "gamma_model", "llm.gamma.model" },
	{ "git_bash_path", "runtime.git_bash_path" },
};

std::string or_default(std::string value, std::string_view fallback) {
	return value.empty() ? std::string(fallback) : value;
}

//null は「消す」
std::optional<std::string> setting_text(const Json& value) {
	if (value.is_null()) return std::nullopt;
	return js::to_string(value);
}

void put(settings::Patch& patch, const std::string& key, const Json* value) {
	if (value) patch.insert_or_assign(key, setting_text(*value));
}

Json masked(const std::string& key) {
	return key.empty() ? "" : kMasked;
}

}

Config load_config(const settings::Values& values, const EnvLookup& env) {
	Config config;
	for (const TaskInfo& task : all_tasks()) {
		const std::string prefix = "llm." + std::string(task.name);
		config.tasks[task.task] = { or_default(values.text(prefix + ".provider"), info(Provider::claude).name), values.text(prefix + ".model") };
	}
	config.claude_bin = or_default(values.text("llm.bin.claude"), info(Provider::claude).name);
	config.gemini_bin = or_default(values.text("llm.bin.gemini"), info(Provider::gemini).name);
	config.codex_bin = or_default(values.text("llm.bin.codex"), info(Provider::codex).name);
	config.openai_api_key = values.text(kOpenAiKey);
	config.openai_model = values.text("llm.openai.model");
	config.gamma_base_url = or_default(values.text("llm.gamma.base_url"), kGammaDefaultBaseUrl);
	config.gamma_api_key = values.text(kGammaKey);
	config.gamma_model = or_default(values.text("llm.gamma.model"), info(Provider::gamma).default_model);
	config.git_bash_path = or_default(values.text("runtime.git_bash_path"), env("CLAUDE_CODE_GIT_BASH_PATH").value_or(""));
	return config;
}

Json masked_view(const Config& config) {
	Json tasks = Json::object();
	for (const TaskInfo& task : all_tasks()) {
		const TaskChoice& choice = config.tasks.at(task.task);
		tasks.set(std::string(task.name), Json::object({ { "provider", choice.provider }, { "model", choice.model } }));
	}
	return Json::object({
		{ "tasks", std::move(tasks) },
		{ "bins", Json::object({ { "claude", config.claude_bin }, { "gemini", config.gemini_bin }, { "codex", config.codex_bin } }) },
		{ "openai_api_key", masked(config.openai_api_key) },
		{ "openai_model", config.openai_model },
		{ "gamma_base_url", config.gamma_base_url },
		{ "gamma_api_key", masked(config.gamma_api_key) },
		{ "gamma_model", config.gamma_model },
		{ "git_bash_path", config.git_bash_path },
		{ "openai_api_key_set", !config.openai_api_key.empty() },
		{ "gamma_api_key_set", !config.gamma_api_key.empty() },
	});
}

settings::Patch config_patch(const Json& body) {
	settings::Patch patch;
	for (const auto& [task, choice] : body.at("tasks").members()) {
		put(patch, "llm." + task + ".provider", choice.find("provider"));
		put(patch, "llm." + task + ".model", choice.find("model"));
	}
	for (const auto& [name, bin] : body.at("bins").members()) put(patch, "llm.bin." + name, &bin);
	for (const TextField& field : kTextFields) put(patch, field.key, body.find(field.name));
	for (const char* key : { kOpenAiKey, kGammaKey }) {
		if (const auto found = patch.find(key); found != patch.end() && found->second == kMasked) patch.erase(found);
	}
	return patch;
}

}
