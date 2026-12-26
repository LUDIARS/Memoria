// Domain: service-runtime
#pragma once
//WebPush の経路 (server/routes/push.ts)
#include "chains/ledger.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "push/sender.hpp"

namespace memoria::server::push {

//GET /api/push/vapid-public-key、POST /api/push/{subscribe,test}、GET /api/push/subscriptions、DELETE /api/push/subscriptions/{id}
[[nodiscard]] http::Routes routes(db::SharedDatabase& database, const Sender& sender, chains::Ledger& ledger);

}
