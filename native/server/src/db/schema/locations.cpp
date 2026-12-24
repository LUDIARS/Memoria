// Domain: persistence
//位置と作業場所
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	R"sql(CREATE TABLE IF NOT EXISTS gps_locations (
      id               INTEGER PRIMARY KEY AUTOINCREMENT,
      user_id          TEXT NOT NULL DEFAULT 'me',
      device_id        TEXT,
      recorded_at      TEXT NOT NULL,
      lat              REAL NOT NULL,
      lon              REAL NOT NULL,
      accuracy_m       REAL,
      altitude_m       REAL,
      velocity_kmh     REAL,
      course_deg       REAL,
      battery_pct      INTEGER,
      conn             TEXT,
      raw_json         TEXT,
      received_at      TEXT NOT NULL DEFAULT (datetime('now')),
      -- 圧縮メタデータ: 停止区間で 2 行 (始点 + 終点) に集約する際、 終点行が
      -- 何件の raw 発行を代表しているかを保持する。
      -- samples_count: この行が代表する raw 発行数 (通常は 1、 圧縮後の終点行は 2+)
      -- samples_first_at: 圧縮窓の開始時刻 (NULL = recorded_at と同じ = 未圧縮)
      samples_count    INTEGER NOT NULL DEFAULT 1,
      samples_first_at TEXT,
      -- 位置照合 (Google Geocoding/Places で取得した日本語の場所説明)
      -- place_resolved_at が NULL なら未解決 / バックフィル対象
      place_name       TEXT,
      place_address    TEXT,
      place_source     TEXT,                       -- 'places' | 'geocode' | 'cached' | 'failed'
      place_resolved_at INTEGER
    );)sql",
	//注: idx_gps_locations_unresolved は ALTER TABLE で place_resolved_at を
	//後付けしてから作るため、 ここでは作らない (旧 DB に対する CREATE INDEX で
	//"no such column" になるのを避ける).
	R"sql(CREATE INDEX IF NOT EXISTS idx_gps_locations_at
      ON gps_locations(recorded_at DESC);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_gps_locations_user_at
      ON gps_locations(user_id, recorded_at DESC);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_gps_locations_dedup
      ON gps_locations(user_id, device_id, recorded_at);)sql",
	R"sql(CREATE TABLE IF NOT EXISTS work_locations (
      id             INTEGER PRIMARY KEY AUTOINCREMENT,
      name           TEXT NOT NULL,
      address        TEXT,
      latitude       REAL,
      longitude      REAL,
      description    TEXT,
      url            TEXT,
      tags           TEXT,
      wifi_ssids     TEXT,
      is_home        INTEGER NOT NULL DEFAULT 0,
      radius_m       INTEGER,
      shareable      INTEGER NOT NULL DEFAULT 0,
      shared_at      TEXT,
      shared_origin  TEXT,
      owner_user_id  TEXT,
      owner_user_name TEXT,
      created_at     TEXT NOT NULL DEFAULT (datetime('now')),
      updated_at     TEXT NOT NULL DEFAULT (datetime('now'))
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_work_locations_created
      ON work_locations(created_at DESC);)sql",
};

}

void ensure_locations_schema(Database& db) {
	run_statements(db, kCreate);
	//wifi_ssids: 起動時の SSID の照合用。is_home: 有線のときの既定の場所。radius_m: 場所ごとの誤差の許容 (NULL なら全体の設定)
	add_missing_columns(db, "work_locations", {
		{ "wifi_ssids", "TEXT" },
		{ "is_home", "INTEGER NOT NULL DEFAULT 0" },
		{ "radius_m", "INTEGER" },
	});
	//圧縮のメタデータと、場所の名前の解決
	add_missing_columns(db, "gps_locations", {
		{ "samples_count", "INTEGER NOT NULL DEFAULT 1" },
		{ "samples_first_at", "TEXT" },
		{ "place_name", "TEXT" },
		{ "place_address", "TEXT" },
		{ "place_source", "TEXT" },
		{ "place_resolved_at", "INTEGER" },
	});
	//place_resolved_at を足した後でないと作れない
	db.exec(R"sql(CREATE INDEX IF NOT EXISTS idx_gps_locations_unresolved
           ON gps_locations(place_resolved_at) WHERE place_resolved_at IS NULL)sql");
}

}
