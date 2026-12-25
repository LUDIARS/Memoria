// Domain: llm-observatory
#pragma once
//LLM の使用量の口 (server/llm-usage/router.ts)。同じ端末からだけ通す (app.cpp)
#include "config.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "llm_usage/sync.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::llm_usage {

struct RouteDeps {
	db::SharedDatabase& database;
	UsageSync& sync;
	chains::Ledger& chains;
	EnvLookup env;
	runtime::StopFlag stop;
};

//GET /api/llm-usage・/remaining、GET・POST /api/llm-usage/sync。チェーンで残量を読むのは POST /api/llm-usage/remaining
[[nodiscard]] http::Routes routes(const RouteDeps& deps);

}
