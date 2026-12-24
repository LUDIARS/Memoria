// Domain: books
#pragma once
//持っている本の、空いている書誌を埋める (server/books/enrich.ts)。評価・感想・読んだ日・題名には触らない
#include <optional>

#include <portus/json.hpp>

#include "books/book_settings.hpp"
#include "books/lookup.hpp"
#include "db/shared_database.hpp"

namespace memoria::server::books {

//{ id, title, filled, warning }。無い本なら nullopt
[[nodiscard]] std::optional<portus::Json> enrich_book(db::SharedDatabase& database, const LookupDeps& deps, const Config& config, double id);

//著者も ISBN も無い本を、古いほうから 20 冊まで。{ targets, results }
[[nodiscard]] portus::Json enrich_missing_books(db::SharedDatabase& database, const LookupDeps& deps, const Config& config);

}
