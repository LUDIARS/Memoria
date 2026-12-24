// Domain: ai-hub
#pragma once
//LLM に頼む仕事の種類と、選べる LLM の一覧 (server/llm.ts の表)
#include <optional>
#include <span>
#include <string_view>

namespace memoria::server::llm {

enum class Task {
	summarize, dig, dig_preview, cloud_extract, cloud_validate,
	domain_classify, page_summary,
	diary_work, diary_highlights, diary_weekly,
	meal_vision, meal_calorie,
	app_classify,
	recommendation_agent, recommendation_synthesize,
	endpoint_identify,
	discord_route,
	rss_score, rss_summarize, rss_digest,
	weather_rain_verify, weather_likely_place,
	article_topics, article_write, article_tags, ai_advice,
	task_review, task_triage,
	release_extract, release_summarize,
	book_suggest, book_bib_lookup,
	plugin_llm,
};

struct TaskInfo {
	Task task;
	std::string_view name;
	std::string_view claude_model;		//Claude で動かすときの既定。空なら LLM ごとの既定
};

enum class Provider {
	algorithm,	//AI を使わない
	claude, codex, gemini,
	openai,
	gamma,		//手元の LLM (Ollama など、OpenAI と同じ形の口を持つもの)
};

enum class ProviderKind { none, cli, api };

struct ModelOption {
	std::string_view id;
	std::string_view label;
};

struct ProviderInfo {
	Provider provider;
	std::string_view name;				//CLI はコマンドの既定の名前も兼ねる
	std::string_view label;
	ProviderKind kind;
	bool supports_tools;
	bool supports_model;
	std::string_view default_model;		//空なら既定なし
	std::span<const ModelOption> models;
};

[[nodiscard]] std::span<const TaskInfo> all_tasks();
[[nodiscard]] const TaskInfo& info(Task task);

[[nodiscard]] std::span<const ProviderInfo> all_providers();
[[nodiscard]] const ProviderInfo& info(Provider provider);
[[nodiscard]] std::optional<Provider> find_provider(std::string_view name);
[[nodiscard]] const char* kind_name(ProviderKind kind);

}
