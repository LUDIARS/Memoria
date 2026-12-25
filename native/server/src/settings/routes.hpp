// Domain: http-api
#pragma once
//設定の画面の口: 手引き・プライバシー・地図の鍵・受け口の鍵・はじめての案内・接続先
#include <functional>

#include "config.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "chains/ledger.hpp"

namespace memoria::server::settings {

//on_activity_flags は、アプリと Steam の控えの入り切りが変わったときに、保存した後で呼ぶ
[[nodiscard]] http::Routes routes(db::SharedDatabase& database, const ServerConfig& config, EnvLookup env, chains::Ledger& ledger, std::function<void()> on_activity_flags);

}
