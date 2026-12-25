// Domain: activity-tracking
#pragma once
//Steam の控えの口 (/api/activity/steam/*)
#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "steam/collector.hpp"

namespace memoria::server::steam {

[[nodiscard]] http::Routes routes(db::SharedDatabase& database, Collector& collector, chains::Ledger& ledger);

}
