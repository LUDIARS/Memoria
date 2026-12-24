// Domain: daily-briefing
#include "recommendations/availability.hpp"

#include "llm/llm_config.hpp"
#include "settings/store.hpp"

namespace memoria::server::recommendations {

std::optional<std::string> why_unavailable(db::SharedDatabase& database, const EnvLookup& env) {
	const llm::Config config = llm::load_config(database.with(settings::load), env);
	const std::string& agent = config.tasks.at(llm::Task::recommendation_agent).provider;
	const std::string& synthesize = config.tasks.at(llm::Task::recommendation_synthesize).provider;
	if (agent == "algorithm") return "recommendation_agent が AI に設定されていません";
	if (synthesize == "algorithm") return "recommendation_synthesize が AI に設定されていません";
	if ((agent == "openai" || synthesize == "openai") && config.openai_api_key.empty()) return "OpenAI API key が未設定です";
	return std::nullopt;
}

}
