// Domain: persistence
//ブックマーク (本文・分類・アクセスの履歴)
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	R"sql(CREATE TABLE IF NOT EXISTS bookmarks (
      id                INTEGER PRIMARY KEY AUTOINCREMENT,
      url               TEXT NOT NULL,
      title             TEXT NOT NULL,
      html_path         TEXT NOT NULL,
      summary           TEXT,
      memo              TEXT NOT NULL DEFAULT '',
      status            TEXT NOT NULL DEFAULT 'pending',
      error             TEXT,
      created_at        TEXT NOT NULL DEFAULT (datetime('now')),
      updated_at        TEXT NOT NULL DEFAULT (datetime('now')),
      last_accessed_at  TEXT,
      access_count      INTEGER NOT NULL DEFAULT 0
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_bookmarks_status
      ON bookmarks(status);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_bookmarks_url
      ON bookmarks(url);)sql",
	R"sql(CREATE TABLE IF NOT EXISTS bookmark_categories (
      bookmark_id INTEGER NOT NULL REFERENCES bookmarks(id) ON DELETE CASCADE,
      category    TEXT NOT NULL,
      PRIMARY KEY (bookmark_id, category)
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_bookmark_categories_category
      ON bookmark_categories(category);)sql",
	R"sql(CREATE TABLE IF NOT EXISTS accesses (
      id           INTEGER PRIMARY KEY AUTOINCREMENT,
      bookmark_id  INTEGER NOT NULL REFERENCES bookmarks(id) ON DELETE CASCADE,
      accessed_at  TEXT NOT NULL DEFAULT (datetime('now'))
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_accesses_bookmark
      ON accesses(bookmark_id, accessed_at DESC);)sql",
};

}

void ensure_bookmarks_schema(Database& db) {
	run_statements(db, kCreate);
	//共有のメタデータ (Hub)。owner_user_id が NULL なら手元のもの
	add_missing_columns(db, "bookmarks", {
		{ "owner_user_id", "TEXT" },
		{ "owner_user_name", "TEXT" },
		{ "shared_at", "TEXT" },
		{ "shared_origin", "TEXT" },
	});
	add_missing_columns(db, "bookmarks", {
		{ "last_accessed_at", "TEXT" },
		{ "access_count", "INTEGER NOT NULL DEFAULT 0" },
	});
}

}
