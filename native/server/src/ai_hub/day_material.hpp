// Domain: ai-hub
#pragma once
//1 日の作業の記録を、LLM に見せる 1 つの文にする (server/ai-hub/collect.ts と session-log.ts)
#include <string>

#include "config.hpp"
#include "db/shared_database.hpp"

namespace memoria::server::ai_hub {

//活動の記録と、あれば作業の記録のファイル (<MEMORIA_SESSION_LOG_DIR>/<日付>.md)
[[nodiscard]] std::string day_material(db::SharedDatabase& database, const EnvLookup& env, const std::string& date);

}
