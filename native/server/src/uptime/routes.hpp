#pragma once
//本体の稼働の記録を見る口 (/api/events・/api/uptime・/api/worklog/server-events)
//  記録を書くほう (起動・停止・途切れの検出と heartbeat.json) は B4
#include <filesystem>

#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::uptime {

[[nodiscard]] http::Routes routes(db::SharedDatabase& database, const std::filesystem::path& data_dir);

}
