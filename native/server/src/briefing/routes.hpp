// Domain: daily-briefing
#pragma once
//ブリーフィングの下見と試し送り (server/routes/briefing.ts)
#include "briefing/delivery.hpp"
#include "chains/ledger.hpp"
#include "http/route_table.hpp"

namespace memoria::server::briefing {

[[nodiscard]] http::Routes routes(Materials materials, DiscordOutlet discord, chains::Ledger& ledger);

}
