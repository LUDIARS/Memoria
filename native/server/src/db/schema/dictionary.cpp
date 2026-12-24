// Domain: persistence
//用語の辞書・ワードクラウド・除外語
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	R"sql(CREATE TABLE IF NOT EXISTS dictionary_entries (
      id           INTEGER PRIMARY KEY AUTOINCREMENT,
      term         TEXT NOT NULL UNIQUE,
      definition   TEXT,
      notes        TEXT,
      created_at   TEXT NOT NULL DEFAULT (datetime('now')),
      updated_at   TEXT NOT NULL DEFAULT (datetime('now'))
    );)sql",
	R"sql(CREATE TABLE IF NOT EXISTS dictionary_links (
      entry_id      INTEGER NOT NULL REFERENCES dictionary_entries(id) ON DELETE CASCADE,
      source_kind   TEXT NOT NULL,
      source_id     INTEGER NOT NULL,
      added_at      TEXT NOT NULL DEFAULT (datetime('now')),
      PRIMARY KEY (entry_id, source_kind, source_id)
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_dict_links_entry
      ON dictionary_links(entry_id);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_dict_links_source
      ON dictionary_links(source_kind, source_id);)sql",
	R"sql(CREATE TABLE IF NOT EXISTS word_clouds (
      id                  INTEGER PRIMARY KEY AUTOINCREMENT,
      origin              TEXT NOT NULL,
      origin_dig_id       INTEGER,
      origin_bookmark_id  INTEGER REFERENCES bookmarks(id) ON DELETE CASCADE,
      parent_cloud_id     INTEGER,
      parent_word         TEXT,
      label               TEXT NOT NULL,
      status              TEXT NOT NULL DEFAULT 'pending',
      error               TEXT,
      result_json         TEXT,
      created_at          TEXT NOT NULL DEFAULT (datetime('now'))
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_word_clouds_created
      ON word_clouds(created_at DESC);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_word_clouds_bookmark
      ON word_clouds(origin_bookmark_id);)sql",
};

}

void ensure_dictionary_schema(Database& db) {
	run_statements(db, kCreate);
	add_missing_columns(db, "dictionary_entries", {
		{ "owner_user_id", "TEXT" },
		{ "owner_user_name", "TEXT" },
		{ "shared_at", "TEXT" },
		{ "shared_origin", "TEXT" },
	});
	if (add_missing_columns(db, "word_clouds", { { "origin_bookmark_id", "INTEGER" } })) {
		db.exec("CREATE INDEX IF NOT EXISTS idx_word_clouds_bookmark ON word_clouds(origin_bookmark_id)");
	}
	db.exec(R"sql(CREATE TABLE IF NOT EXISTS user_stopwords (
      word        TEXT PRIMARY KEY,
      lower       TEXT NOT NULL,
      created_at  TEXT NOT NULL DEFAULT (datetime('now'))
    ))sql");
	db.exec("CREATE INDEX IF NOT EXISTS idx_user_stopwords_lower ON user_stopwords(lower)");
}

}
