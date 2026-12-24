// Domain: persistence
//RSS
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	R"sql(CREATE TABLE IF NOT EXISTS rss_feeds (
      id              INTEGER PRIMARY KEY AUTOINCREMENT,
      url             TEXT NOT NULL UNIQUE,
      kind            TEXT NOT NULL DEFAULT 'rss',
      title           TEXT,
      site_url        TEXT,
      description     TEXT,
      category        TEXT,
      enabled         INTEGER NOT NULL DEFAULT 1,
      last_fetched_at TEXT,
      last_status     TEXT,
      last_error      TEXT,
      created_at      TEXT NOT NULL DEFAULT (datetime('now'))
    );)sql",
	R"sql(CREATE TABLE IF NOT EXISTS rss_articles (
      id           INTEGER PRIMARY KEY AUTOINCREMENT,
      feed_id      INTEGER NOT NULL REFERENCES rss_feeds(id) ON DELETE CASCADE,
      guid         TEXT NOT NULL,
      url          TEXT NOT NULL,
      title        TEXT NOT NULL,
      summary      TEXT,
      author       TEXT,
      image_url    TEXT,
      meta_json    TEXT,
      published_at TEXT,
      ai_score     REAL,
      ai_reason    TEXT,
      ai_matched   TEXT,
      ai_status    TEXT NOT NULL DEFAULT 'pending',
      ai_summary   TEXT,
      starred      INTEGER NOT NULL DEFAULT 0,
      read_at      TEXT,
      notified_at  TEXT,
      fetched_at   TEXT NOT NULL DEFAULT (datetime('now')),
      UNIQUE(feed_id, guid)
    );)sql",
	R"sql(CREATE TABLE IF NOT EXISTS rss_interests (
      id         INTEGER PRIMARY KEY AUTOINCREMENT,
      label      TEXT NOT NULL,
      prompt     TEXT NOT NULL,
      weight     REAL NOT NULL DEFAULT 1.0,
      enabled    INTEGER NOT NULL DEFAULT 1,
      created_at TEXT NOT NULL DEFAULT (datetime('now'))
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_rss_articles_feed
      ON rss_articles(feed_id, published_at DESC);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_rss_articles_score
      ON rss_articles(ai_score DESC);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_rss_articles_pending
      ON rss_articles(ai_status);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_rss_articles_published
      ON rss_articles(published_at DESC);)sql",
	R"sql(CREATE TABLE IF NOT EXISTS rss_digests (
      id          INTEGER PRIMARY KEY AUTOINCREMENT,
      date        TEXT NOT NULL UNIQUE,
      content     TEXT NOT NULL,
      article_ids TEXT NOT NULL DEFAULT '[]',
      created_at  TEXT NOT NULL DEFAULT (datetime('now'))
    );)sql",
};

}

void ensure_rss_schema(Database& db) {
	run_statements(db, kCreate);
	add_missing_columns(db, "rss_articles", {
		{ "ai_summary", "TEXT" },
	});
}

}
