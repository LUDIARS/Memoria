// Domain: persistence
#pragma once
#include <filesystem>

#include "db/schema/schema.hpp"

namespace memoria::server::db {

inline constexpr const char* kDatabaseFile = "memoria.db";

//<data_dir>/memoria.db を開く (無ければ作る)。WAL・外部キー ON・ロック待ち 5 秒は Node 版 (better-sqlite3) と同じ。
//スキーマは触らないので、続けて ensure_all_schemas() を呼ぶ
[[nodiscard]] Database open_database(const std::filesystem::path& data_dir);

}
