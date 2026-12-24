// Domain: memo-and-diary
#pragma once
//その日の日記のメモの末尾へ「HH:MM 本文」を 1 行足す (server/shared/diary-append.ts)。前の本文は消さない
#include <cstdint>
#include <string>

#include "diary/entries.hpp"

namespace memoria::server::diary {

void append_note(db::Database& db, const Entries& entries, const std::string& line, std::int64_t now_ms);

}
