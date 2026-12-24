// Domain: persistence
//開発の進み具合の日次集計 (server/dev-throughput/)
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

void ensure_dev_throughput_schema(Database& db) {
	db.exec(R"sql(CREATE TABLE IF NOT EXISTS dev_throughput_daily (
      day          TEXT PRIMARY KEY,
      rv_merged    INTEGER NOT NULL DEFAULT 0,
      rv_by_repo   TEXT NOT NULL DEFAULT '{}',
      commits      INTEGER,
      collected_at TEXT NOT NULL
    ))sql");
	add_missing_columns(db, "dev_throughput_daily", { { "code_additions", "INTEGER" } });
	db.exec(R"sql(CREATE TABLE IF NOT EXISTS dev_throughput_code_cache_v1 (
    repo TEXT NOT NULL, sha TEXT NOT NULL, additions INTEGER NOT NULL,
    PRIMARY KEY (repo, sha)
  ))sql");
}

}
