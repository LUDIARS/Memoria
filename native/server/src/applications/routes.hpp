// Domain: activity-tracking
#pragma once
//使ったアプリの辞書の口 (/api/activity/applications)
#include "applications/application_jobs.hpp"
#include "http/route_table.hpp"

namespace memoria::server::applications {

[[nodiscard]] http::Routes routes(const ApplicationDeps& deps);

}
