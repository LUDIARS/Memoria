// Domain: persistence
//出席のチェックイン
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	//出席チェックイン (Aedilis → Memoria webhook、 CONTRACTS.md §5)。
	//在席ログの 1 種としてローカルに記録する。 個人データは user_id アンカー
	//のみ ([[project_personal_data_rule]])。 生 PII は持たない。
	R"sql(CREATE TABLE IF NOT EXISTS attendance_events (
      id            INTEGER PRIMARY KEY AUTOINCREMENT,
      user_id       TEXT NOT NULL,
      facility_id   TEXT NOT NULL,
      checked_in_at INTEGER NOT NULL,
      reservation_id TEXT,
      source        TEXT NOT NULL DEFAULT 'aedilis',
      event_type    TEXT NOT NULL DEFAULT 'attendance.checked_in',
      ingested_at   TEXT NOT NULL DEFAULT (datetime('now'))
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_attendance_events_user
      ON attendance_events(user_id, checked_in_at DESC);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_attendance_events_recent
      ON attendance_events(checked_in_at DESC);)sql",
	//同一の出席 (同 user × 同施設 × 同時刻) を二重記録しない。 webhook は
	//fire-and-forget で再送されうるので冪等ガードを置く。
	R"sql(CREATE UNIQUE INDEX IF NOT EXISTS idx_attendance_events_dedup
      ON attendance_events(user_id, facility_id, checked_in_at);)sql",
};

}

void ensure_attendance_schema(Database& db) {
	run_statements(db, kCreate);
}

}
