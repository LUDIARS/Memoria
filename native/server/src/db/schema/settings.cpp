// Domain: persistence
//設定と WebPush の購読
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	R"sql(CREATE TABLE IF NOT EXISTS app_settings (
      key   TEXT PRIMARY KEY,
      value TEXT
    );)sql",
	R"sql(CREATE TABLE IF NOT EXISTS push_subscriptions (
      id          INTEGER PRIMARY KEY AUTOINCREMENT,
      endpoint    TEXT NOT NULL UNIQUE,
      p256dh      TEXT NOT NULL,
      auth        TEXT NOT NULL,
      label       TEXT,
      user_agent  TEXT,
      created_at  TEXT NOT NULL DEFAULT (datetime('now')),
      revoked_at  TEXT
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_push_subscriptions_active
      ON push_subscriptions(revoked_at) WHERE revoked_at IS NULL;)sql",
};

}

void ensure_settings_schema(Database& db) {
	run_statements(db, kCreate);
}

}
