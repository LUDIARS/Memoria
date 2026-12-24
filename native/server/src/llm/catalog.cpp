// Domain: ai-hub
#include "llm/catalog.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>

namespace memoria::server::llm {

namespace {

//数が多い短い仕事は haiku、長文と品質が要るものは opus
constexpr TaskInfo kTasks[] = {
	{ Task::summarize, "summarize", "" },
	{ Task::dig, "dig", "" },
	{ Task::dig_preview, "dig_preview", "" },
	{ Task::cloud_extract, "cloud_extract", "" },
	{ Task::cloud_validate, "cloud_validate", "" },
	{ Task::domain_classify, "domain_classify", "sonnet" },
	{ Task::page_summary, "page_summary", "sonnet" },
	{ Task::diary_work, "diary_work", "sonnet" },
	{ Task::diary_highlights, "diary_highlights", "opus[1m]" },
	{ Task::diary_weekly, "diary_weekly", "opus[1m]" },
	{ Task::meal_vision, "meal_vision", "sonnet" },
	{ Task::meal_calorie, "meal_calorie", "sonnet" },
	{ Task::app_classify, "app_classify", "sonnet" },
	{ Task::recommendation_agent, "recommendation_agent", "sonnet" },
	{ Task::recommendation_synthesize, "recommendation_synthesize", "opus[1m]" },
	{ Task::endpoint_identify, "endpoint_identify", "sonnet" },
	{ Task::discord_route, "discord_route", "" },
	{ Task::rss_score, "rss_score", "haiku" },
	{ Task::rss_summarize, "rss_summarize", "haiku" },
	{ Task::rss_digest, "rss_digest", "sonnet" },
	{ Task::weather_rain_verify, "weather_rain_verify", "sonnet" },
	{ Task::weather_likely_place, "weather_likely_place", "sonnet" },
	{ Task::article_topics, "article_topics", "sonnet" },
	{ Task::article_write, "article_write", "opus[1m]" },
	{ Task::article_tags, "article_tags", "haiku" },
	{ Task::ai_advice, "ai_advice", "sonnet" },
	{ Task::task_review, "task_review", "sonnet" },
	{ Task::task_triage, "task_triage", "sonnet" },
	{ Task::release_extract, "release_extract", "sonnet" },
	{ Task::release_summarize, "release_summarize", "haiku" },
	{ Task::book_suggest, "book_suggest", "sonnet" },
	{ Task::book_bib_lookup, "book_bib_lookup", "sonnet" },
	{ Task::plugin_llm, "plugin_llm", "sonnet" },
};

constexpr ModelOption kClaudeModels[] = {
	{ "sonnet", "Sonnet (default)" },
	{ "haiku", "Haiku (fast)" },
	{ "opus", "Opus" },
	{ "opus[1m]", "Opus (1M context)" },
	{ "fable", "Fable" },
};
constexpr ModelOption kCodexModels[] = {
	{ "sol", "Sol (default)" },
	{ "astra", "Astra" },
	{ "luna", "Luna" },
};
constexpr ModelOption kGeminiModels[] = {
	{ "gemini-2.5-flash", "Gemini 2.5 Flash (default)" },
	{ "gemini-2.5-pro", "Gemini 2.5 Pro" },
};
constexpr ModelOption kGammaModels[] = {
	{ "gemma4:12b", "Gemma 4 12B (default)" },
	{ "qwen2.5-coder:14b", "Qwen2.5 Coder 14B" },
};

constexpr ProviderInfo kProviders[] = {
	{ Provider::algorithm, "algorithm", "アルゴリズム (AI なし)", ProviderKind::none, false, false, "", {} },
	{ Provider::claude, "claude", "Claude CLI", ProviderKind::cli, true, true, "sonnet", kClaudeModels },
	{ Provider::codex, "codex", "Codex CLI", ProviderKind::cli, false, true, "sol", kCodexModels },
	{ Provider::gemini, "gemini", "Gemini CLI", ProviderKind::cli, false, true, "gemini-2.5-flash", kGeminiModels },
	{ Provider::openai, "openai", "OpenAI API", ProviderKind::api, false, true, "", {} },
	{ Provider::gamma, "gamma", "Gamma (ローカル LLM / Ollama)", ProviderKind::api, false, true, "gemma4:12b", kGammaModels },
};

//列挙の値をそのまま添字に使えること
constexpr bool is_in_order() {
	for (std::size_t i = 0; i < std::size(kTasks); ++i) {
		if (static_cast<std::size_t>(kTasks[i].task) != i) return false;
	}
	for (std::size_t i = 0; i < std::size(kProviders); ++i) {
		if (static_cast<std::size_t>(kProviders[i].provider) != i) return false;
	}
	return static_cast<std::size_t>(Task::plugin_llm) + 1 == std::size(kTasks) && static_cast<std::size_t>(Provider::gamma) + 1 == std::size(kProviders);
}
static_assert(is_in_order());

}

std::span<const TaskInfo> all_tasks() {
	return kTasks;
}

const TaskInfo& info(Task task) {
	return kTasks[static_cast<std::size_t>(task)];
}

std::span<const ProviderInfo> all_providers() {
	return kProviders;
}

const ProviderInfo& info(Provider provider) {
	return kProviders[static_cast<std::size_t>(provider)];
}

std::optional<Provider> find_provider(std::string_view name) {
	const auto* found = std::find_if(std::begin(kProviders), std::end(kProviders), [&](const ProviderInfo& entry) { return entry.name == name; });
	if (found == std::end(kProviders)) return std::nullopt;
	return found->provider;
}

const char* kind_name(ProviderKind kind) {
	switch (kind) {
	case ProviderKind::none: return "none";
	case ProviderKind::cli: return "cli";
	case ProviderKind::api: return "api";
	}
	return "none";
}

}
