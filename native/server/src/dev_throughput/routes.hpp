// Domain: dev-throughput
#pragma once
#include "db/shared_database.hpp"
#include "dev_throughput/collector.hpp"
#include "http/route_table.hpp"

namespace memoria::server::dev_throughput {

//GET /api/dev-throughput?days=30 は直近 n 日 (新しい順、90 日まで)、POST /api/dev-throughput/sync は今すぐ集め直す (終わりは待たない)
[[nodiscard]] http::Routes routes(db::SharedDatabase& database, Collector& collector, chains::Ledger& ledger);

}
