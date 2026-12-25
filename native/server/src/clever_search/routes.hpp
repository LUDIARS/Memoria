// Domain: clever-search
#pragma once
//横断検索の口 (server/clever-search/router.ts)。Memoria の記録と、Actio にあるタスクをまとめて探す
#include <functional>
#include <vector>

#include "chains/ledger.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::clever_search {

//すべてのタスク (目標も)。タスクの領域が入れる。届かなければ例外
using ReadTasks = std::function<std::vector<portus::Json>()>;

//POST /api/clever-search、GET /api/clever-search/reports・/{id}。同じ端末からだけ
[[nodiscard]] http::Routes routes(db::SharedDatabase& database, ReadTasks read_tasks, chains::Ledger& ledger, const portus::Logger& log);

//タスクのうち、言葉を全部含むもの。検索の写しの行と同じ形にする
[[nodiscard]] std::vector<portus::Json> matching_tasks(const std::vector<portus::Json>& tasks, const std::string& normalized_query);

}
