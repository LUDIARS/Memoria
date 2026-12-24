// Domain: ai-hub
#pragma once
//LLM の設定の画面の口 (/api/llm/config)
#include "config.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::llm {

[[nodiscard]] http::Routes routes(db::SharedDatabase& database, const ServerConfig& server, const EnvLookup& env);

}
