// Domain: persistence
//おすすめ
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	R"sql(CREATE TABLE IF NOT EXISTS recommendation_dismissals (
      url           TEXT PRIMARY KEY,
      dismissed_at  TEXT NOT NULL DEFAULT (datetime('now'))
    );)sql",
	//「参考にならない」と判断したおすすめ。理由は次回以降のAI生成時に
	//除外方針として渡すため、URLだけでなく判断基準も保存する。
	R"sql(CREATE TABLE IF NOT EXISTS recommendation_not_useful (
      id          INTEGER PRIMARY KEY AUTOINCREMENT,
      stable_key  TEXT NOT NULL UNIQUE,
      title       TEXT NOT NULL,
      url         TEXT,
      reason      TEXT NOT NULL,
      created_at  TEXT NOT NULL DEFAULT (datetime('now')),
      updated_at  TEXT NOT NULL DEFAULT (datetime('now'))
    );)sql",
	//テスト中に起きる一時的な障害を、対処すべき課題として再提案しない。
	R"sql(INSERT OR IGNORE INTO recommendation_not_useful
      (stable_key, title, url, reason)
    VALUES
      ('cloudflare-502-test', 'Cloudflare 502（テスト環境）', NULL,
       'テストの過程で発生する一時的な 502 であり、恒久対策・調査・監視強化の提案は不要。');)sql",
	//AI 主導おすすめ run の履歴。 1 run = 6 agent 並列 Sonnet + Opus 統合の結果。
	//agent_logs_json:  各 agent の入出力サマリ (= 「なぜ・どうおすすめしたか」 の根拠)
	//results_json:     Opus 統合済みの最終おすすめリスト (RecommendationItem[])
	//status:           pending / running / done / error
	R"sql(CREATE TABLE IF NOT EXISTS recommendation_runs (
      id              INTEGER PRIMARY KEY AUTOINCREMENT,
      started_at      TEXT NOT NULL DEFAULT (datetime('now')),
      finished_at     TEXT,
      status          TEXT NOT NULL DEFAULT 'pending',
      error           TEXT,
      agent_logs_json TEXT,
      results_json    TEXT,
      model_sonnet    TEXT,
      model_opus      TEXT,
      duration_ms     INTEGER,
      result_count    INTEGER
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_recommendation_runs_started
      ON recommendation_runs(started_at DESC);)sql",
};

}

void ensure_recommendations_schema(Database& db) {
	run_statements(db, kCreate);
}

}
