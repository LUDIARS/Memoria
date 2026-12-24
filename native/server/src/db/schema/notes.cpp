// Domain: persistence
//実装メモ・外部のチャット・取り込んだノートの対応
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	R"sql(CREATE TABLE IF NOT EXISTS implementation_notes (
      id            INTEGER PRIMARY KEY AUTOINCREMENT,
      product       TEXT NOT NULL,
      title         TEXT NOT NULL,
      good_points   TEXT,
      bad_points    TEXT,
      shareable     INTEGER NOT NULL DEFAULT 0,
      shared_at     TEXT,
      shared_origin TEXT,
      created_at    TEXT NOT NULL DEFAULT (datetime('now')),
      updated_at    TEXT NOT NULL DEFAULT (datetime('now'))
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_implementation_notes_created
      ON implementation_notes(created_at DESC);)sql",
	R"sql(CREATE TABLE IF NOT EXISTS external_chat_messages (
      id             INTEGER PRIMARY KEY AUTOINCREMENT,
      source         TEXT NOT NULL,
      conversation_id TEXT,
      role           TEXT,
      content        TEXT NOT NULL,
      metadata_json  TEXT,
      received_at    TEXT NOT NULL DEFAULT (datetime('now'))
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_external_chat_received
      ON external_chat_messages(received_at DESC);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_external_chat_source
      ON external_chat_messages(source, received_at DESC);)sql",
};

}

void ensure_notes_schema(Database& db) {
	run_statements(db, kCreate);
	add_missing_columns(db, "implementation_notes", {
		{ "shared_at", "TEXT" },
		{ "shared_origin", "TEXT" },
		{ "attachment_type", "TEXT" },
		{ "attachment_value", "TEXT" },
	});
	//呼び出し側の external_id と Tabula のノートの対応。再送で 2 つ目を作らないため
	db.exec(R"sql(CREATE TABLE IF NOT EXISTS external_notes (
    external_id TEXT PRIMARY KEY, source TEXT NOT NULL, note_id TEXT NOT NULL,
    note_url TEXT NOT NULL, created_at TEXT NOT NULL DEFAULT (datetime('now'))
  ))sql");
}

}
