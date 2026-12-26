// Domain: daily-briefing
#pragma once
//おすすめの口 (/api/recommendations*)
#include "chains/ledger.hpp"
#include "config.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "recommendations/maker.hpp"
#include "recommendations/runs.hpp"

namespace memoria::server::recommendations {

struct RouteDeps {
	db::SharedDatabase& database;
	Runs& runs;
	Maker& maker;
	EnvLookup env;
	chains::Ledger& chains;
};

[[nodiscard]] http::Routes routes(const RouteDeps& deps);

}
