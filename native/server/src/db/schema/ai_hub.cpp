// Domain: persistence
//AI ハブ (記事・種・助言・外へ出さない語)
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	//AI ハブ (🤖 AI タブ)。 前日の作業ログから自動生成する技術記事・記事ネタ・
	//週次の AI 助言を保持する。 すべて個人の作業ログ由来の派生物でローカル完結
	//([[project_personal_data_rule]])。
	R"sql(CREATE TABLE IF NOT EXISTS ai_articles (
      id          INTEGER PRIMARY KEY AUTOINCREMENT,
      title       TEXT NOT NULL,
      body_md     TEXT NOT NULL,              -- 記事本文 (Markdown)
      topic_key   TEXT,                       -- 重複排除キー (repo:theme 等)
      source_refs TEXT,                       -- JSON 配列: [{kind, ref, repo}]
      origin      TEXT NOT NULL DEFAULT 'digest', -- 'digest' | 'requested'
      for_date    TEXT,                       -- 対象作業日 YYYY-MM-DD
      -- 転写先 note.id (NULL=未転写)。 notes.id は UUID (TEXT) なので TEXT で持つ
      -- (spec の "INTEGER" は note id が UUID 化される前の名残。 実体に合わせる)。
      note_id     TEXT,
      created_at  TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ','now'))
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_ai_articles_created ON ai_articles(created_at DESC);)sql",
	R"sql(CREATE TABLE IF NOT EXISTS ai_article_seeds (
      id          INTEGER PRIMARY KEY AUTOINCREMENT,
      title       TEXT NOT NULL,
      summary     TEXT,                       -- なぜ記事になるか
      angle       TEXT,                       -- 提案アングル
      source_refs TEXT,                       -- JSON
      for_date    TEXT,
      status      TEXT NOT NULL DEFAULT 'pending', -- 'pending'|'requested'|'done'|'dismissed'
      article_id  INTEGER,                    -- 記事化済みなら ai_articles.id
      created_at  TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ','now'))
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_ai_seeds_status ON ai_article_seeds(status, created_at DESC);)sql",
	R"sql(CREATE TABLE IF NOT EXISTS ai_advice (
      id           INTEGER PRIMARY KEY AUTOINCREMENT,
      for_date     TEXT NOT NULL,             -- 生成対象日 YYYY-MM-DD
      body_md      TEXT NOT NULL,             -- 助言本文 (Markdown)
      data_summary TEXT,                      -- JSON: 投入データの件数等
      created_at   TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ','now'))
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_ai_advice_for_date ON ai_advice(for_date DESC);)sql",
	//実績 / AIノートを Hub へ出す前の禁止語辞書 (spec/data/hub-social.md §8)。
	//private リポ名・顧客名を共有前にスキャンで弾くための正本。
	R"sql(CREATE TABLE IF NOT EXISTS achievement_redaction_terms (
      term       TEXT PRIMARY KEY,
      origin     TEXT NOT NULL,
      created_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ','now'))
    );)sql",
};

}

void ensure_ai_hub_schema(Database& db) {
	run_statements(db, kCreate);
	add_missing_columns(db, "ai_articles", {
		{ "tags", "TEXT" },
	});
	db.exec("CREATE INDEX IF NOT EXISTS idx_ai_articles_for_date ON ai_articles(for_date DESC)");
}

}
