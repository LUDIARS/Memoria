// Domain: concordia-integration
#pragma once
//判断ルールの見直し: 判断への OK / NG と、ルールの一覧・状態・手での追加 (/api/blackbox)
#include <string>
#include <vector>

#include "blackbox/engine.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::blackbox {

//domains は、ルールの一覧で分野を指定しないときに出す分野
[[nodiscard]] http::Routes routes(db::SharedDatabase& database, Engine& engine, std::vector<std::string> domains);

}
