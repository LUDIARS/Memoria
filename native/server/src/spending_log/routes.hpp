// Domain: spending-log
#pragma once
//支出の口 (server/spending-log/)。金額・場所・品名を含むので、同じ端末からだけ通し (app.cpp)、中身をログに出さない
#include "chains/ledger.hpp"
#include "config.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::spending_log {

struct RouteDeps {
	db::SharedDatabase& database;
	EnvLookup env;
	runtime::StopFlag stop;
	chains::Ledger& chains;
};

//GET /api/spending-logs/stays・/analytics
[[nodiscard]] http::Routes insight_routes(const RouteDeps& deps);
//GET・PUT /api/spending-logs/advice/settings、GET・POST /api/spending-logs/advice
[[nodiscard]] http::Routes advice_routes(const RouteDeps& deps);
//GET /api/spending-logs、POST /api/spending-logs/sync
[[nodiscard]] http::Routes sync_routes(const RouteDeps& deps);

}
