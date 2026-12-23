#pragma once
//設定の画面の口: 手引き・プライバシー・地図の鍵・受け口の鍵・はじめての案内・接続先
#include "config.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::settings {

[[nodiscard]] http::Routes routes(db::SharedDatabase& database, const ServerConfig& config, EnvLookup env, runtime::StopFlag stop);

}
