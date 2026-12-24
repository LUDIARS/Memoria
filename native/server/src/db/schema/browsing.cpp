// Domain: persistence
//閲覧の記録・ページの情報・ドメインの辞書
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	R"sql(CREATE TABLE IF NOT EXISTS page_visits (
      url            TEXT PRIMARY KEY,
      title          TEXT,
      first_seen_at  TEXT NOT NULL DEFAULT (datetime('now')),
      last_seen_at   TEXT NOT NULL DEFAULT (datetime('now')),
      visit_count    INTEGER NOT NULL DEFAULT 1
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_page_visits_last_seen
      ON page_visits(last_seen_at DESC);)sql",
	R"sql(CREATE TABLE IF NOT EXISTS page_metadata (
      url               TEXT PRIMARY KEY,
      title             TEXT,
      meta_description  TEXT,
      og_title          TEXT,
      og_description    TEXT,
      og_image          TEXT,
      og_type           TEXT,
      content_type      TEXT,
      http_status       INTEGER,
      summary           TEXT,
      kind              TEXT,
      status            TEXT NOT NULL DEFAULT 'pending',
      error             TEXT,
      fetched_at        TEXT
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_page_metadata_status
      ON page_metadata(status);)sql",
	R"sql(CREATE TABLE IF NOT EXISTS domain_catalog (
      domain        TEXT PRIMARY KEY,
      title         TEXT,
      site_name     TEXT,
      description   TEXT,
      can_do        TEXT,
      kind          TEXT,
      notes         TEXT,
      user_edited   INTEGER NOT NULL DEFAULT 0,
      status        TEXT NOT NULL DEFAULT 'pending',
      error         TEXT,
      fetched_at    TEXT
    );)sql",
	R"sql(CREATE TABLE IF NOT EXISTS visit_events (
      id          INTEGER PRIMARY KEY AUTOINCREMENT,
      url         TEXT NOT NULL,
      domain      TEXT,
      title       TEXT,
      visited_at  TEXT NOT NULL DEFAULT (datetime('now'))
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_visit_events_visited_at
      ON visit_events(visited_at DESC);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_visit_events_domain
      ON visit_events(domain);)sql",
};

}

void ensure_browsing_schema(Database& db) {
	run_statements(db, kCreate);
	add_missing_columns(db, "domain_catalog", {
		{ "site_name", "TEXT" },
		{ "can_do", "TEXT" },
		{ "notes", "TEXT" },
		{ "user_edited", "INTEGER NOT NULL DEFAULT 0" },
		{ "domain_private", "INTEGER NOT NULL DEFAULT 0" },
	});
	//拡張以外 (DNS / SNI の記録) から来た閲覧のための列
	add_missing_columns(db, "visit_events", {
		{ "device_label", "TEXT" },
		{ "device_os", "TEXT" },
		{ "source", "TEXT" },
	});
}

}
