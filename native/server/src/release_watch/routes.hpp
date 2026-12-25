// Domain: release-watch
#pragma once
#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "release_watch/collector.hpp"

namespace memoria::server::release_watch {

//GET・PUT /api/release-watch/config、GET /api/release-watch/digest、POST /api/release-watch/refresh[?source=<相手>]
[[nodiscard]] http::Routes routes(db::SharedDatabase& database, Collector& collector, chains::Ledger& ledger);

}
