// Domain: persistence
//ディグ (深掘りの調べもの)
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	R"sql(CREATE TABLE IF NOT EXISTS dig_sessions (
      id            INTEGER PRIMARY KEY AUTOINCREMENT,
      query         TEXT NOT NULL,
      created_at    TEXT NOT NULL DEFAULT (datetime('now')),
      status        TEXT NOT NULL DEFAULT 'pending',
      error         TEXT,
      result_json   TEXT,
      preview_json  TEXT,
      raw_results_json TEXT,
      theme         TEXT,
      -- レビュー画面から起こした dig の出自 (= レビュー画面の対応するファイル下に
      -- 再表示するため)。 origin_kind = 'review' / NULL のいずれか。
      origin_kind   TEXT,
      origin_repo   TEXT,
      origin_date   TEXT,
      origin_file   TEXT
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_dig_sessions_created
      ON dig_sessions(created_at DESC);)sql",
};

}

void ensure_dig_schema(Database& db) {
	run_statements(db, kCreate);
	add_missing_columns(db, "dig_sessions", {
		{ "preview_json", "TEXT" },
	});
	if (add_missing_columns(db, "dig_sessions", { { "theme", "TEXT" } })) {
		db.exec(R"sql(CREATE INDEX IF NOT EXISTS idx_dig_sessions_theme
              ON dig_sessions(theme, created_at DESC))sql");
	}
	add_missing_columns(db, "dig_sessions", {
		{ "raw_results_json", "TEXT" },
		{ "origin_kind", "TEXT" },
		{ "origin_repo", "TEXT" },
		{ "origin_date", "TEXT" },
		{ "origin_file", "TEXT" },
	});
	//レビュー画面から起こした dig だけの索引。列を足した後でないと作れない
	db.exec(R"sql(CREATE INDEX IF NOT EXISTS idx_dig_sessions_origin_review
            ON dig_sessions(origin_kind, origin_repo, origin_date, origin_file, created_at DESC)
           WHERE origin_kind = 'review')sql");
	add_missing_columns(db, "dig_sessions", {
		{ "owner_user_id", "TEXT" },
		{ "owner_user_name", "TEXT" },
		{ "shared_at", "TEXT" },
		{ "shared_origin", "TEXT" },
	});
}

}
