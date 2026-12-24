// Domain: daily-briefing
#pragma once
//おすすめを作り直し、できあがるまで待つ (Discord からの頼みと、毎朝の投稿)
#include <portus/json.hpp>

#include "db/shared_database.hpp"
#include "recommendations/runs.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::recommendations {

//作っている途中のものは取り消して始める。戻り値はおすすめの配列。作れなかったら理由を書いた std::runtime_error、停止は runtime::Stopped。
//数分かかるので、DB の鍵を持ったまま呼ばない
[[nodiscard]] portus::Json make_now(Runs& runs, db::SharedDatabase& database, const runtime::StopFlag& stop);

}
