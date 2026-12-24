// Domain: persistence
#pragma once
//テスト用の、メモリの中だけの DB と、1 つの値を読む近道
#include <cstdint>
#include <string>

#include "db/schema/schema.hpp"

namespace memoria::server::testing_support {

inline db::Database memory_db() {
	lapilli::sqlite::OpenOptions options;
	options.create = true;
	return db::Database::open(":memory:", options);
}

inline std::string scalar_text(db::Database& db, const std::string& sql) {
	return db.prepare(sql).first([](const auto& row) { return row.column_text(0); }).value_or("(no row)");
}

inline std::int64_t scalar_int(db::Database& db, const std::string& sql) {
	return db.prepare(sql).first([](const auto& row) { return row.column_int64(0); }).value_or(-1);
}

}
