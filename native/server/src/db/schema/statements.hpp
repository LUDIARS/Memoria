// Domain: persistence
#pragma once
//スキーマの用意で使う小さな道具 (スキーマのファイルだけが使う)
#include <initializer_list>
#include <span>
#include <string_view>

#include "db/schema/schema.hpp"

namespace memoria::server::db {

struct ColumnDef {
	std::string_view name;
	std::string_view ddl;	//型と制約。例: "INTEGER NOT NULL DEFAULT 0"
};

//上から順に実行する
void run_statements(Database& db, std::span<const char* const> statements);

//テーブルに無い列だけを ALTER TABLE で足す。1 つでも足したら true (足したときだけ作る索引などに使う)
bool add_missing_columns(Database& db, std::string_view table, std::initializer_list<ColumnDef> columns);

bool has_column(Database& db, std::string_view table, std::string_view column);

}
