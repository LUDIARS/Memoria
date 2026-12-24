// Domain: spending-log
#include "spending_log/relay_consent.hpp"

#include "settings/store.hpp"
#include "spending_log/contract.hpp"

namespace memoria::server::spending_log {

using portus::Json;

namespace {

constexpr const char* kConsentKey = "spending_advice.consent";
constexpr const char* kBaseUrlKey = "spending_advice.local_llm_base_url";
constexpr const char* kModelKey = "spending_advice.local_llm_model";
constexpr const char* kDefaultBaseUrl = "http://127.0.0.1:11434/v1";		//Ollama の OpenAI 互換の口
constexpr const char* kDefaultModel = "gemma4:12b";

}

AdviceSettings read_advice_settings(db::Database& db) {
	const settings::Values values = settings::load(db);
	return {
		.has_consent = values.find(kConsentKey) == "1",
		.base_url = values.find(kBaseUrlKey).value_or(kDefaultBaseUrl),
		.model = values.find(kModelKey).value_or(kDefaultModel),
	};
}

void write_advice_settings(db::Database& db, const AdviceSettingsPatch& patch) {
	settings::Patch changes;
	if (patch.consent) changes[kConsentKey] = *patch.consent ? "1" : "0";
	if (patch.base_url) changes[kBaseUrlKey] = *patch.base_url;
	if (patch.model) changes[kModelKey] = *patch.model;
	settings::save(db, changes);
}

Json settings_view(const AdviceSettings& settings) {
	return Json::object({ { "consent", settings.has_consent }, { "base_url", settings.base_url }, { "model", settings.model } });
}

const char* relay_scope(bool has_consent) {
	return has_consent ? kDiaryAndAdvice : kDiaryOnly;
}

}
