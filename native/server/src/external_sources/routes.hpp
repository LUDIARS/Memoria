// Domain: http-api
#pragma once
//端末の外から届く記録 (位置情報・DNS / SNI) の届き具合 (/api/external/stats)。「外部情報設定」の画面が見る
//  DNS / SNI を送り込む側 (Legatus) は移さないが、前に届いた行はそのまま数える
#include "config.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::external_sources {

[[nodiscard]] http::Routes routes(db::SharedDatabase& database, const EnvLookup& env);

}
