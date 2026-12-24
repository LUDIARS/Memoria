// Domain: task-management
#pragma once
#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::staleness {

//GET /api/staleness。開きっぱなしの画面が、読み直しの要る所を軽く確かめるための印。値は前と違うかどうかだけを見る
[[nodiscard]] http::Routes routes(db::SharedDatabase& database);

}
