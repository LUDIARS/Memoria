// Domain: persistence
//天気の記録
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	//天気スナップショット。 1 fetch = 1 行 append。 同じ date に複数行入る
	//(= 朝・昼・夜と再 fetch しても履歴は残す)。 日記生成は date の最新行を読む。
	//current/hourly/daily は Open-Meteo の payload を分割して保存。
	R"sql(CREATE TABLE IF NOT EXISTS weather_snapshots (
      id           INTEGER PRIMARY KEY AUTOINCREMENT,
      fetched_at   INTEGER NOT NULL,
      date         TEXT NOT NULL,
      lat          REAL NOT NULL,
      lon          REAL NOT NULL,
      current_json TEXT,
      hourly_json  TEXT,
      daily_json   TEXT
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_weather_snapshots_date
      ON weather_snapshots(date DESC, fetched_at DESC);)sql",
	//マルチソース・アンサンブルの保存。 1 fetch = 1 行。 全API の予報を時刻別に
	//突き合わせた結果 (hours_json) と、 どのソースが成功したか (sources_json) を残す。
	//spec/feature/weather-multisource.md / spec/data/weather.md。
	R"sql(CREATE TABLE IF NOT EXISTS weather_ensemble_snapshots (
      id                  INTEGER PRIMARY KEY AUTOINCREMENT,
      fetched_at          INTEGER NOT NULL,
      date                TEXT NOT NULL,
      lat                 REAL NOT NULL,
      lon                 REAL NOT NULL,
      label               TEXT,
      agreement_threshold REAL NOT NULL,
      sources_json        TEXT NOT NULL,
      hours_json          TEXT NOT NULL
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_weather_ensemble_fetched
      ON weather_ensemble_snapshots(fetched_at DESC);)sql",
};

}

void ensure_weather_schema(Database& db) {
	run_statements(db, kCreate);
}

}
