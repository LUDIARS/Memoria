// Domain: persistence
//LINE の中継
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	R"sql(CREATE TABLE IF NOT EXISTS line_relay_links (
    talk      TEXT PRIMARY KEY,
    linked_at TEXT NOT NULL
  ))sql",
	R"sql(CREATE TABLE IF NOT EXISTS line_relay_link_codes (
    code       TEXT PRIMARY KEY,
    expires_at TEXT NOT NULL,
    used_at    TEXT,
    created_at TEXT NOT NULL
  ))sql",
	R"sql(CREATE TABLE IF NOT EXISTS line_relay_pending (
    id         TEXT PRIMARY KEY,
    talk       TEXT NOT NULL,
    action     TEXT NOT NULL CHECK (action IN ('task', 'diary')),
    text       TEXT NOT NULL,
    expires_at TEXT NOT NULL
  ))sql",
};

}

void ensure_line_relay_schema(Database& db) {
	run_statements(db, kCreate);
	db.exec("CREATE INDEX IF NOT EXISTS idx_line_relay_pending_talk ON line_relay_pending (talk)");
}

}
