// Domain: books
#pragma once
//読んだ本の記録を取り込む (server/books/import.ts) と、年に 1 度の取り込みの催促
#include <cstdint>
#include <vector>

#include <portus/json.hpp>

#include "books/reading_records.hpp"
#include "db/schema/schema.hpp"

namespace memoria::server::books {

//最後の取り込みと催促 (app_settings の books.import_state)。{ lastImportedOn, lastImportedCount, lastReminderOn }
[[nodiscard]] portus::Json import_state(db::Database& db);

//読んだことだけを入れ、評価と感想には触らない。{ parsed, inserted, updated, skipped }
portus::Json import_records(db::Database& db, const std::vector<ReadingRecord>& records, std::int64_t now_ms);

//前の取り込みと催促から 1 年たったか (Discord の段が使う)
[[nodiscard]] bool should_remind_import(db::Database& db, std::int64_t now_ms);
void mark_import_reminded(db::Database& db, std::int64_t now_ms);

}
