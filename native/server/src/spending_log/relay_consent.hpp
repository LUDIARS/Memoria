// Domain: spending-log
#pragma once
//支出を手元の LLM へ渡すことへの本人の同意と、その相手 (server/spending-log/settings.ts・relay-policy.ts)。始めは「同意なし」
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::spending_log {

struct AdviceSettings {
	bool has_consent = false;
	std::string base_url;
	std::string model;
};

struct AdviceSettingsPatch {
	std::optional<bool> consent;
	std::optional<std::string> base_url;
	std::optional<std::string> model;
};

[[nodiscard]] AdviceSettings read_advice_settings(db::Database& db);
void write_advice_settings(db::Database& db, const AdviceSettingsPatch& patch);
[[nodiscard]] portus::Json settings_view(const AdviceSettings& settings);

//いまの同意で、記録に付ける範囲
[[nodiscard]] const char* relay_scope(bool has_consent);

}
