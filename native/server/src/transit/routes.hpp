// Domain: transit-rides
#pragma once
//駅の検索と、乗った電車の記録 (server/routes/transit.ts)。経路の検索は画面が Google マップを開くだけ
#include "config.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::transit {

[[nodiscard]] http::Routes routes(db::SharedDatabase& database, EnvLookup env, runtime::StopFlag stop);

}
