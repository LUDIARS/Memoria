// Domain: location-and-presence
#pragma once
//作業場所の一覧と、いまいる場所の判定、その日の仕事のまとまり (server/routes/workplace.ts)
#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::workplaces {

//stop は本体が終わるときの印 (外への問い合わせと OS のコマンドを打ち切る)
[[nodiscard]] http::Routes routes(db::SharedDatabase& database, runtime::StopFlag stop);

}
