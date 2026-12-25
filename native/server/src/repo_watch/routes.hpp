// Domain: concordia-integration
#pragma once
//作業一覧に出すリポの口 (/api/repos)
#include "chains/ledger.hpp"
#include "config.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::repo_watch {

[[nodiscard]] http::Routes routes(db::SharedDatabase& database, EnvLookup env, runtime::StopFlag stop, chains::Ledger& ledger);

}
