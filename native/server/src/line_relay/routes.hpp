// Domain: line-integration
#pragma once
//LINE の連携 (Concordia 経由) の経路 (server/routes/line-relay.ts)
#include "chains/ledger.hpp"
#include "config.hpp"
#include "http/route_table.hpp"
#include "line_relay/conversation.hpp"

namespace memoria::server::line_relay {

//POST /api/integrations/line/webhook (Concordia だけが呼ぶ)、/api/line/relay と、その下の token・link-code (設定の画面)
[[nodiscard]] http::Routes routes(const ConversationDeps& deps, const EnvLookup& env, chains::Ledger& ledger);

}
