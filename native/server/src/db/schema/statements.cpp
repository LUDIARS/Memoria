// Domain: persistence
#include "db/schema/statements.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace memoria::server::db {

void run_statements(Database& db, std::span<const char* const> statements) {
	for (const char* sql : statements) db.exec(sql);
}

bool add_missing_columns(Database& db, std::string_view table, std::initializer_list<ColumnDef> columns) {
	const std::vector<std::string> existing = db.table_columns(table);
	bool added = false;
	for (const ColumnDef& column : columns) {
		if (std::find(existing.begin(), existing.end(), column.name) != existing.end()) continue;
		//名前も DDL もこのソースに書いた定数だけが来る (外からの値は混ざらない)
		std::string sql = "ALTER TABLE ";
		sql.append(table).append(" ADD COLUMN ").append(column.name).append(" ").append(column.ddl);
		db.exec(sql);
		added = true;
	}
	return added;
}

bool has_column(Database& db, std::string_view table, std::string_view column) {
	const std::vector<std::string> existing = db.table_columns(table);
	return std::find(existing.begin(), existing.end(), column) != existing.end();
}

}
