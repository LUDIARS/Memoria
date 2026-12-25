// Domain: books
#pragma once
//持っている本の、空いている書誌を埋める (server/books/enrich.ts)。評価・感想・読んだ日・題名には触らない
#include <cstddef>
#include <optional>

#include <portus/json.hpp>

#include "books/book_settings.hpp"
#include "books/lookup.hpp"
#include "db/shared_database.hpp"

namespace memoria::server::books {

//look_up の単位と saved を足して進める。{ id, title, filled, warning }。無い本なら nullopt
[[nodiscard]] std::optional<portus::Json> enrich_book(db::SharedDatabase& database, const LookupDeps& deps, const Config& config, double id, chains::Step& step);

//著者も ISBN も無い本を、古いほうから 20 冊まで。5 冊ずつの束を、at_once 本ずつ並べる。{ targets, results }
[[nodiscard]] portus::Json enrich_missing_books(db::SharedDatabase& database, const LookupDeps& deps, const Config& config, std::size_t at_once, chains::Step& step);

}
