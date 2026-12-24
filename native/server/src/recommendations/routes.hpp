// Domain: daily-briefing
#pragma once
//おすすめの口 (/api/recommendations*)
#include "config.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "recommendations/runs.hpp"

namespace memoria::server::recommendations {

[[nodiscard]] http::Routes routes(db::SharedDatabase& database, Runs& runs, const EnvLookup& env);

}
