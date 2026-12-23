#pragma once
//WebPush の購読 (端末ごとの届け先)。送る側と VAPID の鍵は E2 の段で足す
#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::push {

//POST /api/push/subscribe、GET /api/push/subscriptions、DELETE /api/push/subscriptions/{id}
[[nodiscard]] http::Routes subscription_routes(db::SharedDatabase& database);

}
