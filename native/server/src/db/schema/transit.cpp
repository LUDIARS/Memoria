// Domain: persistence
//駅の一覧と乗車の記録
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	//is_terminal: 同一 line 内で prev_station もしくは next_station が NULL
	//(= 路線の端) なら 1。 ヒューリスティック。
	R"sql(CREATE TABLE IF NOT EXISTS stations (
      id            INTEGER PRIMARY KEY AUTOINCREMENT,
      name          TEXT NOT NULL,
      line          TEXT NOT NULL,
      prefecture    TEXT,
      lat           REAL NOT NULL,
      lon           REAL NOT NULL,
      postal        TEXT,
      prev_station  TEXT,
      next_station  TEXT,
      is_terminal   INTEGER NOT NULL DEFAULT 0,
      imported_at   TEXT NOT NULL DEFAULT (datetime('now')),
      UNIQUE(name, line, prefecture)
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_stations_name        ON stations(name);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_stations_prefecture  ON stations(prefecture);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_stations_latlon      ON stations(lat, lon);)sql",
	//乗った電車/バスの記録。 検索結果 (= ekispert 経路) からそのまま取り込んでも、
	//手動入力でも作れる。 segments_json は SearchSegment[] と互換 (= 1 経路に
	//複数 line 乗換が入る)。 from_lat/lon は記録時点の GPS (= 開始駅周辺)、
	//移動経路 (= tracks) と時系列でマージする際に使う。 終了駅側の lat/lon は
	//arrival_lat/lon に保持。
	R"sql(CREATE TABLE IF NOT EXISTS transit_rides (
      id                INTEGER PRIMARY KEY AUTOINCREMENT,
      recorded_at       TEXT NOT NULL DEFAULT (datetime('now')),
      from_station      TEXT NOT NULL,
      to_station        TEXT NOT NULL,
      line_name         TEXT,
      train_type        TEXT,
      departure_at      TEXT,
      arrival_at        TEXT,
      duration_min      INTEGER,
      fare_yen          INTEGER,
      from_lat          REAL,
      from_lon          REAL,
      arrival_lat       REAL,
      arrival_lon       REAL,
      transfer_count    INTEGER NOT NULL DEFAULT 0,
      segments_json     TEXT,
      notes             TEXT,
      -- GPS 自動検出の出自を保持 (= detector からのみセット):
      detected_from_gps INTEGER NOT NULL DEFAULT 0,
      gps_start_id      INTEGER,
      gps_end_id        INTEGER,
      max_speed_kmh     REAL
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_transit_rides_departure
      ON transit_rides(departure_at DESC);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_transit_rides_recorded
      ON transit_rides(recorded_at DESC);)sql",
	//gps_end_id 一意化で detector 再実行時の重複作成を防ぐ。
	R"sql(CREATE UNIQUE INDEX IF NOT EXISTS idx_transit_rides_gps_end
      ON transit_rides(gps_end_id) WHERE gps_end_id IS NOT NULL;)sql",
};

}

void ensure_transit_schema(Database& db) {
	run_statements(db, kCreate);
	//GPS から見つけた乗車の出自
	add_missing_columns(db, "transit_rides", {
		{ "detected_from_gps", "INTEGER NOT NULL DEFAULT 0" },
		{ "gps_start_id", "INTEGER" },
		{ "gps_end_id", "INTEGER" },
		{ "max_speed_kmh", "REAL" },
	});
	db.exec(R"sql(CREATE UNIQUE INDEX IF NOT EXISTS idx_transit_rides_gps_end
             ON transit_rides(gps_end_id) WHERE gps_end_id IS NOT NULL)sql");
}

}
