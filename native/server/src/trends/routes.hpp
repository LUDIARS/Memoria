// Domain: usage-trends
#pragma once
//傾向の口 (/api/trends/*) と、分類の一覧 (/api/categories)
#include "chains/ledger.hpp"
#include "config.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::trends {

[[nodiscard]] http::Routes routes(db::SharedDatabase& database, const EnvLookup& env, runtime::StopFlag stop, chains::Ledger& ledger);

}
