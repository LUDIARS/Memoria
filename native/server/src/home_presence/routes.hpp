// Domain: home-presence-notice
#pragma once
//帰宅と出発の知らせの設定と試し送り (server/routes/home-presence.ts)。自宅と今の場所の座標は返さない
#include "chains/ledger.hpp"
#include "config.hpp"
#include "home_presence/notice.hpp"
#include "http/route_table.hpp"

namespace memoria::server::home_presence {

[[nodiscard]] http::Routes routes(NoticeDeps deps, const EnvLookup& env, chains::Ledger& ledger);

}
