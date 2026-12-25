// Domain: books
#pragma once
//良かった本の著者とシリーズの新刊を探す (server/books/new-release.ts)
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "books/candidate.hpp"
#include "books/book_settings.hpp"
#include "books/sources/access.hpp"
#include "books/watch.hpp"
#include "chains/work.hpp"
#include "db/shared_database.hpp"

namespace memoria::server::books {

//持っていない・発売日が設定の幅に入る・(著者を追うときは) 著者の名前が合う、の全部に当たる本。発売日の新しい順
[[nodiscard]] std::vector<Candidate> only_new(std::vector<Candidate> candidates, const WatchTarget& target, const Config& config, const std::set<std::string>& owned, std::int64_t now_ms);

//追いかける相手の全部を、10 件ずつの束 (targets の単位) を at_once 本ずつ並べて回り、初めて見つけたものを書く。{ checkedTargets, found, errors, ranAt }
[[nodiscard]] portus::Json check_new_releases(db::SharedDatabase& database, const Access& access, const Config& config, std::int64_t now_ms, std::size_t at_once, chains::Step& step);

}
