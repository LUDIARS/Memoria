// Domain: feed-ingestion
#pragma once
//関東の運行情報を見る口 (server/rail-status/router.ts)
#include "http/route_table.hpp"
#include "rail_status/board.hpp"

namespace memoria::server::rail_status {

[[nodiscard]] http::Routes routes(const Board& board);

}
