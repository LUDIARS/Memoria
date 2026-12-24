// Domain: location-and-presence
#pragma once
#include "config.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::attendance {

//在席の記録。Aedilis からの出席の知らせを受けて (受け口の鍵で確かめる)、手元に 1 行残す
[[nodiscard]] http::Routes routes(db::SharedDatabase& database, EnvLookup env);

}
