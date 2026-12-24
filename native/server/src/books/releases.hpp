// Domain: books
#pragma once
//見つけた新刊 (book_new_releases 表)
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "books/candidate.hpp"
#include "books/watch.hpp"
#include "db/schema/schema.hpp"

namespace memoria::server::books {

//同じ対象で同じ題名のものがもうあれば何もせず nullopt。何度巡回しても、知らせは 1 度だけになる
std::optional<portus::Json> record_release(db::Database& db, const WatchTarget& target, const Candidate& candidate, std::int64_t now_ms);

//消していないものを、発売日の新しい順に
[[nodiscard]] portus::Json list_releases(db::Database& db, double limit);
bool dismiss_release(db::Database& db, double id, std::int64_t now_ms);

//まだ知らせていないものを、見つけた順に (Discord の段が使う)
[[nodiscard]] portus::Json unannounced_releases(db::Database& db, double limit);
void mark_announced(db::Database& db, const std::vector<double>& ids, std::int64_t now_ms);

}
