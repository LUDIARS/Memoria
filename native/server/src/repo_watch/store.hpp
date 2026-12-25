// Domain: concordia-integration
#pragma once
//作業一覧に出すリポ (repo_watch) と、その PR・Issue の控え (repo_watch_items)
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"
#include "repo_watch/github_summary.hpp"
#include "repo_watch/repo_input.hpp"

namespace memoria::server::repo_watch {

[[nodiscard]] portus::Json list(db::Database& db);
//前に取れたのが古い順。まだ取れていないものが先
[[nodiscard]] portus::Json stalest(db::Database& db, std::size_t limit);
//無ければ null
[[nodiscard]] portus::Json find(db::Database& db, double id);
//並びの最後に足す。もう登録してあれば nullopt
std::optional<std::int64_t> add(db::Database& db, const Repo& repo);
bool remove(db::Database& db, double id);

//リポを読めなかったときは、理由だけを書き、前に取れた中身と時刻を残す。取れなかった項目も、前の値を残す
void save_summary(db::Database& db, double id, const Summary& summary);
[[nodiscard]] portus::Json items_of(db::Database& db, double repo_id, double limit);

//GitHub の鍵。日記の設定と同じもの。無ければ空
[[nodiscard]] std::string saved_github_token(db::Database& db);

}
