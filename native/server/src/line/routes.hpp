// Domain: line-integration
#pragma once
//LINE へ送る設定の経路 (server/routes/line.ts)
#include "config.hpp"
#include "db/shared_database.hpp"
#include "chains/ledger.hpp"
#include "http/route_table.hpp"
#include "line/client.hpp"

namespace memoria::server::line {

//GET・PUT /api/line/settings、POST /api/line/test
[[nodiscard]] http::Routes routes(db::SharedDatabase& database, const EnvLookup& env, const Api& api, chains::Ledger& ledger);

}
