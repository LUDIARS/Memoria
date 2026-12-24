// Domain: persistence
//日記と週報
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	R"sql(CREATE TABLE IF NOT EXISTS diary_entries (
      date                  TEXT PRIMARY KEY,
      summary               TEXT,
      work_content          TEXT,
      highlights            TEXT,
      notes                 TEXT,
      metrics_json          TEXT,
      github_commits_json   TEXT,
      status                TEXT NOT NULL DEFAULT 'pending',
      error                 TEXT,
      created_at            TEXT NOT NULL DEFAULT (datetime('now')),
      updated_at            TEXT NOT NULL DEFAULT (datetime('now'))
    );)sql",
	R"sql(CREATE TABLE IF NOT EXISTS weekly_reports (
      week_start            TEXT PRIMARY KEY,
      week_end              TEXT NOT NULL,
      month                 TEXT NOT NULL,
      week_in_month         INTEGER NOT NULL,
      summary               TEXT,
      github_summary_json   TEXT,
      status                TEXT NOT NULL DEFAULT 'pending',
      error                 TEXT,
      created_at            TEXT NOT NULL DEFAULT (datetime('now')),
      updated_at            TEXT NOT NULL DEFAULT (datetime('now'))
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_weekly_month
      ON weekly_reports(month);)sql",
	R"sql(CREATE TABLE IF NOT EXISTS diary_settings (
      key    TEXT PRIMARY KEY,
      value  TEXT
    );)sql",
};

}

void ensure_diary_schema(Database& db) {
	run_statements(db, kCreate);
	//work_minutes は LLM が URL の並びから見積もった作業の分数 (開きっぱなしのタブを数えすぎる見積もりの代わり)
	add_missing_columns(db, "diary_entries", {
		{ "work_content", "TEXT" },
		{ "highlights", "TEXT" },
		{ "work_minutes", "INTEGER" },
	});
	//外部のサービスが書き込む節。日記の作り直しやメモと干渉させないため別の表に置く
	db.exec(R"sql(CREATE TABLE IF NOT EXISTS diary_sections (
    date       TEXT NOT NULL,
    source     TEXT NOT NULL,
    title      TEXT NOT NULL,
    markdown   TEXT NOT NULL,
    created_at TEXT NOT NULL DEFAULT (datetime('now')),
    updated_at TEXT NOT NULL DEFAULT (datetime('now')),
    PRIMARY KEY (date, source)
  ))sql");
}

}
