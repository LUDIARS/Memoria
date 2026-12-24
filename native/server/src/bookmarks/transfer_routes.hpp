// Domain: memo-and-diary
#pragma once
//ブックマークの書き出しと取り込み (server/routes/misc.ts の /api/export と /api/import)
#include "bookmarks/html_files.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::bookmarks {

inline constexpr std::size_t kMaxImportBytes = 256 * 1024 * 1024;

[[nodiscard]] http::Routes transfer_routes(db::SharedDatabase& database, const HtmlFiles& files);

}
