// Domain: ai-hub
#pragma once
//作業を AI に任せる口。この PC で承認なしにプログラムを走らせられるので、同じ端末からの直接の要求か、専用の鍵のあるものだけを通す
#include <functional>

#include "agents/runs.hpp"
#include "chains/ledger.hpp"
#include "config.hpp"
#include "http/route_table.hpp"

namespace memoria::server::agents {

struct RouteDeps {
	db::SharedDatabase& database;
	Runs& runs;
	std::filesystem::path data_dir;
	std::function<portus::Json(double id)> find_task;		//無ければ null
	EnvLookup env;											//MEMORIA_AGENT_TOKEN
	chains::Ledger& chains;
};

///api/agent-projects*・/api/agent-runs*・POST /api/tasks/{id}/agent-run (チェーンでも始められる)
[[nodiscard]] http::Routes routes(const RouteDeps& deps);

}
