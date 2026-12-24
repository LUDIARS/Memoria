// Domain: spending-log
#pragma once
//Quaestor から支出の記録を取る (server/spending-log/quaestor-client.ts)
#include <string>

#include <portus/json.hpp>

#include "runtime/stop.hpp"
#include "spending_log/range_query.hpp"

namespace memoria::server::spending_log {

//期間の記録の全体 (check_export を通したもの)。相手はこの端末の中だけで、転送には従わない。失敗は std::exception
[[nodiscard]] portus::Json fetch_export(const std::string& base_url, const DateRange& range, const runtime::StopFlag& stop);

}
