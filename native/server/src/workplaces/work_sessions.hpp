// Domain: location-and-presence
#pragma once
//位置の記録から、その日の仕事のまとまりを見つける (/api/work-sessions)
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::workplaces {

//同じ場所に続けていた間を 1 つにまとめる。60 分以上のものが items、短いものも入れた合計が tallies。
//date は "2026-01-02"
[[nodiscard]] portus::Json work_sessions(db::Database& db, const std::string& date);

}
