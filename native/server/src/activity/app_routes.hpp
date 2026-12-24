// Domain: activity-tracking
#pragma once
//使ったアプリ・遊んだゲーム・仕事の時間と、控えの設定の口 (/api/activity/{apps,games,work-time,settings})
#include "activity/samplers.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::activity {

[[nodiscard]] http::Routes app_routes(db::SharedDatabase& database, Samplers& samplers);

}
