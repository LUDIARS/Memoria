// Domain: memo-and-diary
#pragma once
#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::implementation_notes {

//実装の自慢の記録 /api/implementation-notes (server/routes/impl.ts)
[[nodiscard]] http::Routes routes(db::SharedDatabase& database);

}
