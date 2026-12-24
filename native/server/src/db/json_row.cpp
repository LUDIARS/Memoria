// Domain: persistence
#include "db/json_row.hpp"

#include <stdexcept>
#include <string>

namespace memoria::server::db {

using lapilli::sqlite::ColumnType;
using portus::Json;

namespace {

Json column_to_json(const Statement& row, int index) {
	switch (row.column_type(index)) {
	case ColumnType::integer: return Json(row.column_int64(index));
	case ColumnType::real: return Json(row.column_double(index));
	case ColumnType::text: return Json(row.column_text(index));
	case ColumnType::null: return Json();
	case ColumnType::blob: break;
	}
	throw std::logic_error("column " + row.column_name(index) + " is a blob");
}

}

Json row_to_json(const Statement& row) {
	Json out = Json::object();
	for (int i = 0; i < row.column_count(); ++i) out.set(row.column_name(i), column_to_json(row, i));
	return out;
}

void bind_json(Statement& statement, int index, const Json& value) {
	if (value.is_null()) statement.bind_null(index);
	else if (value.is_string()) statement.bind_text(index, value.as_string());
	else if (value.is_number()) statement.bind_double(index, value.as_number());
	else throw std::invalid_argument("SQLite can only bind numbers, strings and null");
}

void bind_json(Statement& statement, const std::vector<Json>& values) {
	int index = 0;
	for (const Json& value : values) bind_json(statement, ++index, value);
}

Json select_all(Database& db, const char* sql, const std::vector<Json>& values) {
	Statement statement = db.prepare(sql);
	bind_json(statement, values);
	Json out = Json::array();
	statement.for_each([&](const Statement& row) { out.push_back(row_to_json(row)); });
	return out;
}

Json select_one(Database& db, const char* sql, const std::vector<Json>& values) {
	Statement statement = db.prepare(sql);
	bind_json(statement, values);
	return statement.first(row_to_json).value_or(Json());
}

lapilli::sqlite::RunResult execute(Database& db, const char* sql, const std::vector<Json>& values) {
	Statement statement = db.prepare(sql);
	bind_json(statement, values);
	return statement.run();
}

}
