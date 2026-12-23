#pragma once
//今日の日記のメモの終わりに 1 行足す (server/shared/diary-append.ts)。タスクの記録と、LINE からの「にっき」が使う
#include <cstdint>
#include <string>

#include "db/schema/schema.hpp"
#include "diary/entries.hpp"

namespace memoria::server::diary {

//足すのは "HH:MM <line>"。前からあるメモは残す
void append_memo_line(db::Database& db, const Entries& entries, const std::string& line, std::int64_t now_ms);

}
