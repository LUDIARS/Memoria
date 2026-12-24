// Domain: persistence
//ユーザーアプリが日記と傾向に書く表
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	R"sql(CREATE TABLE IF NOT EXISTS plugin_diary_entries (
      id INTEGER PRIMARY KEY AUTOINCREMENT,
      plugin_id TEXT NOT NULL,
      date TEXT NOT NULL,
      summary TEXT NOT NULL,
      data_json TEXT,
      created_at TEXT NOT NULL
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_plugin_diary_date ON plugin_diary_entries(date);)sql",
	R"sql(CREATE TABLE IF NOT EXISTS plugin_trends (
      id INTEGER PRIMARY KEY AUTOINCREMENT,
      plugin_id TEXT NOT NULL,
      series TEXT NOT NULL,
      value REAL NOT NULL,
      unit TEXT,
      at TEXT NOT NULL
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_plugin_trends_lookup ON plugin_trends(plugin_id, series, at);)sql",
};

}

void ensure_plugin_framework_schema(Database& db) {
	run_statements(db, kCreate);
}

}
