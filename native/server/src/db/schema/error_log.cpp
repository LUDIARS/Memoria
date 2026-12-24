// Domain: persistence
//HTTP の失敗の記録 (server/error-log/store.ts)
#include "db/schema/schema.hpp"

namespace memoria::server::db {

void ensure_error_log_schema(Database& db) {
	db.exec(R"sql(CREATE TABLE IF NOT EXISTS app_http_errors (
      id INTEGER PRIMARY KEY AUTOINCREMENT, occurred_at TEXT NOT NULL,
      method TEXT NOT NULL, path TEXT NOT NULL, status INTEGER NOT NULL
    ))sql");
}

}
