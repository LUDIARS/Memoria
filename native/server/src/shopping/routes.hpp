// Domain: shopping-search
#pragma once
///api/shopping: 買い物の設定・毎日の一覧・いちばん安い品の検索。どれも同じ端末からだけ
#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "shopping/collector.hpp"

namespace memoria::server::shopping {

[[nodiscard]] http::Routes routes(db::SharedDatabase& database, Collector& collector, chains::Ledger& ledger);

}
