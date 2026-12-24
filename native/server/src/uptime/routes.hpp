// Domain: service-runtime
#pragma once
//本体の稼働の記録を見る口 (/api/events・/api/uptime・/api/worklog/server-events)
#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "uptime/tracker.hpp"

namespace memoria::server::uptime {

[[nodiscard]] http::Routes routes(db::SharedDatabase& database, const Tracker& tracker);

}
