// Domain: persistence
#pragma once
//DB の行と JSON の行き来。数は better-sqlite3 と同じくすべて double で渡す
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::db {

using Statement = lapilli::sqlite::Statement;

//いまの行を { 列名: 値 } にする。blob は JSON にできないので std::logic_error
[[nodiscard]] portus::Json row_to_json(const Statement& row);

//null・文字列・数だけを受ける (ほかは std::invalid_argument。better-sqlite3 も断る)
void bind_json(Statement& statement, int index, const portus::Json& value);
void bind_json(Statement& statement, const std::vector<portus::Json>& values);

//SELECT のすべての行、最初の行 (無ければ null)
[[nodiscard]] portus::Json select_all(Database& db, const char* sql, const std::vector<portus::Json>& values = {});
[[nodiscard]] portus::Json select_one(Database& db, const char* sql, const std::vector<portus::Json>& values = {});

//INSERT / UPDATE / DELETE
lapilli::sqlite::RunResult execute(Database& db, const char* sql, const std::vector<portus::Json>& values = {});

}
