// Domain: persistence
//活動 (サーバーの稼働・開発・アプリ・Steam)
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	R"sql(CREATE TABLE IF NOT EXISTS server_events (
      id           INTEGER PRIMARY KEY AUTOINCREMENT,
      type         TEXT NOT NULL,
      occurred_at  TEXT NOT NULL,
      ended_at     TEXT,
      duration_ms  INTEGER,
      details_json TEXT
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_server_events_at
      ON server_events(occurred_at DESC);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_server_events_type
      ON server_events(type);)sql",
	//開発系の活動イベント (git commit / Claude Code prompt 等) を時系列で保存。
	//ブラウザ閲覧 (visit_events) では拾えない作業 (スマホ開発、 ターミナル作業
	//中心の日) を可視化し、 仕事時間推定の根拠にする。
	//kind: 'git_commit' | 'claude_code_prompt' (将来追加可能)
	//source: kind 別の文脈 (リポ名 / セッション ID 等)
	//ref_id: 一意性のあるキー (commit sha / prompt UUID) — 重複登録防止
	//content: 短い本文 (commit message 1 行目 / プロンプト先頭〜200 文字)
	//metadata_json: JSON で kind 別の追加情報 (branch, author, model, cwd 等)
	R"sql(CREATE TABLE IF NOT EXISTS activity_events (
      id            INTEGER PRIMARY KEY AUTOINCREMENT,
      kind          TEXT NOT NULL,
      occurred_at   TEXT NOT NULL,
      source        TEXT,
      ref_id        TEXT,
      content       TEXT,
      metadata_json TEXT,
      ingested_at   TEXT NOT NULL DEFAULT (datetime('now'))
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_activity_events_at
      ON activity_events(occurred_at DESC);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_activity_events_kind_at
      ON activity_events(kind, occurred_at DESC);)sql",
	//同一 ref_id (sha 等) の重複登録を防ぐ — kind+ref_id の組で一意。
	R"sql(CREATE UNIQUE INDEX IF NOT EXISTS idx_activity_events_ref
      ON activity_events(kind, ref_id) WHERE ref_id IS NOT NULL;)sql",
	//アプリ活動サンプル: 一定周期 (default 30秒) で PC の活動を記録する。
	//foreground row = 取得時に最前面だったプロセス (= 1 サンプル 1 件)。
	//同じ sample_at に複数 process 行を入れない設計 (= 表面に出ていたものだけ
	//残す。 全プロセス列挙は別運用)。 集計はカウント * sample_interval_sec で
	//おおよその使用時間を出す。
	R"sql(CREATE TABLE IF NOT EXISTS app_samples (
      id                  INTEGER PRIMARY KEY AUTOINCREMENT,
      sampled_at          TEXT NOT NULL,
      process_name        TEXT NOT NULL,
      window_title        TEXT,
      sample_interval_sec INTEGER NOT NULL DEFAULT 30
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_app_samples_at ON app_samples(sampled_at DESC);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_app_samples_proc_at ON app_samples(process_name, sampled_at);)sql",
	//applications: process_name 単位で「何のアプリか」 を AI 分類するカタログ。
	//domain_catalog と同じパターン。
	//kind は以下のいずれか (UI 側 enum):
	//game     — ゲーム (= 🎮 ゲームタブに集計、 「仕事時間」 にはカウントしない)
	//work     — 仕事系 (= IDE / オフィスツール / ターミナル等、 仕事時間にカウント)
	//browser  — ブラウザ (= Chrome / Edge 等)
	//messaging— Discord / Slack / Teams 等
	//media    — 動画 / 音楽プレイヤー
	//creative — Photoshop / Blender / DAW 等
	//other    — 上記に当てはまらない
	R"sql(CREATE TABLE IF NOT EXISTS applications (
      process_name  TEXT PRIMARY KEY,
      name          TEXT,
      kind          TEXT,
      description   TEXT,
      icon_url      TEXT,
      user_edited   INTEGER NOT NULL DEFAULT 0,
      status        TEXT NOT NULL DEFAULT 'pending',
      error         TEXT,
      classified_at TEXT
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_applications_kind ON applications(kind);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_applications_status ON applications(status);)sql",
	//Steam recently-played スナップショット。 1 時間おきに Web API で取得して
	//各 game 行を 1 つ insert。 集計 (今日の Steam プレイ時間) は同じ appid の
	//連続スナップショット間で playtime_forever_min の差分から出す。
	R"sql(CREATE TABLE IF NOT EXISTS steam_activity (
      id                   INTEGER PRIMARY KEY AUTOINCREMENT,
      sampled_at           TEXT NOT NULL,
      appid                INTEGER NOT NULL,
      name                 TEXT NOT NULL,
      playtime_2weeks_min  INTEGER,
      playtime_forever_min INTEGER,
      img_icon_url         TEXT
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_steam_activity_at ON steam_activity(sampled_at DESC);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_steam_activity_app ON steam_activity(appid, sampled_at);)sql",
	//Steam Store API (= keyless) で appid → name を解決するキャッシュ。
	//VDF fallback で uninstalled な appid は appmanifest_<appid>.acf が無いので
	//「appid:XXXXX」 にしか出来ない。 起動後に Store API で resolve して
	//このテーブルに入れる → 以後の表示で name を上書き。 一度解決した name は
	//永続化する (= 再取得しない)。 not_found=1 (= delisted/private) のみ 7 日後に再試行。
	R"sql(CREATE TABLE IF NOT EXISTS steam_apps_cache (
      appid           INTEGER PRIMARY KEY,
      name            TEXT,
      header_image    TEXT,
      type            TEXT,
      short_desc      TEXT,
      fetched_at      TEXT NOT NULL DEFAULT (datetime('now')),
      not_found       INTEGER NOT NULL DEFAULT 0
    );)sql",
};

}

void ensure_activity_schema(Database& db) {
	run_statements(db, kCreate);
}

}
