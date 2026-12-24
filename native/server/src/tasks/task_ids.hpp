// Domain: task-management
#pragma once
//Actio のタスクの番号 (文字列) と、Memoria が外へ見せる番号 (数) の対応 (server/tasks/identity.ts)。手元に残すのはこれだけ
#include <cstdint>
#include <optional>
#include <string>

#include "db/schema/schema.hpp"

namespace memoria::server::tasks {

//見せる番号。初めて見たものには振る。old_id は、Memoria から移したタスクの元の番号 (同じ番号のまま見せる)。
//元の番号が、もう別のタスクに結び付いていれば std::runtime_error
[[nodiscard]] std::int64_t local_id(db::Database& db, const std::string& actio_id, std::optional<std::int64_t> old_id);

//Actio の番号。知らなければ nullopt
[[nodiscard]] std::optional<std::string> remote_id(db::Database& db, double id);

}
