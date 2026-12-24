// Domain: memo-and-diary
#pragma once
//用語の辞書と除外語の経路 (server/routes/dict.ts の /api/dictionary* と /api/stopwords*)
#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::dictionary {

[[nodiscard]] http::Routes routes(db::SharedDatabase& database);

}
