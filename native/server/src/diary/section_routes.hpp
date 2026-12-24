// Domain: memo-and-diary
#pragma once
///api/diary/:date/sections*。読むのは誰でも、書くのは同じ端末からだけ
#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::diary {

[[nodiscard]] http::Routes section_routes(db::SharedDatabase& database);

}
