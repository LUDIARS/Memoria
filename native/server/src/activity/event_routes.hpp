// Domain: activity-tracking
#pragma once
//活動の記録の口 (/api/activity/event・/api/activity/events)。git や Claude Code のフックが送ってくる
#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::activity {

[[nodiscard]] http::Routes event_routes(db::SharedDatabase& database);

}
