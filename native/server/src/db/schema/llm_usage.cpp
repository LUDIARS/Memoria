// Domain: persistence
//LLM の使用量
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	R"sql(CREATE TABLE IF NOT EXISTS llm_usage_sources (
      source_path TEXT PRIMARY KEY,
      provider TEXT NOT NULL,
      session_id TEXT,
      modified_ms REAL NOT NULL,
      size_bytes INTEGER NOT NULL,
      imported_at TEXT NOT NULL,
      error TEXT
    );)sql",
	R"sql(CREATE TABLE IF NOT EXISTS llm_usage_records (
      source_path TEXT NOT NULL,
      session_id TEXT NOT NULL,
      provider TEXT NOT NULL,
      usage_date TEXT NOT NULL,
      model TEXT NOT NULL,
      effort TEXT NOT NULL,
      repo_path TEXT,
      started_at TEXT,
      ended_at TEXT,
      context_count INTEGER NOT NULL,
      input_tokens INTEGER NOT NULL,
      cached_input_tokens INTEGER NOT NULL,
      cache_write_5m_tokens INTEGER NOT NULL,
      cache_write_1h_tokens INTEGER NOT NULL,
      output_tokens INTEGER NOT NULL,
      total_tokens INTEGER NOT NULL,
      cost_usd REAL NOT NULL,
      cost_basis TEXT NOT NULL,
      imported_at TEXT NOT NULL,
      PRIMARY KEY (source_path, usage_date, model, effort),
      FOREIGN KEY (source_path) REFERENCES llm_usage_sources(source_path) ON DELETE CASCADE
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_llm_usage_records_date
      ON llm_usage_records(usage_date DESC);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_llm_usage_records_session
      ON llm_usage_records(provider, session_id);)sql",
	//One row per provider response. Replaces llm_usage_records as the source of
	//the dashboard; the legacy aggregate table is kept untouched, never dropped.
	R"sql(CREATE TABLE IF NOT EXISTS llm_usage_responses (
      provider TEXT NOT NULL,
      response_id TEXT NOT NULL,
      session_id TEXT NOT NULL,
      agent_id TEXT,
      family_id TEXT NOT NULL,
      is_origin INTEGER NOT NULL,
      source_path TEXT NOT NULL,
      occurred_at TEXT NOT NULL,
      occurred_ms INTEGER NOT NULL,
      usage_date TEXT NOT NULL,
      model TEXT NOT NULL,
      effort TEXT NOT NULL,
      repo_path TEXT,
      input_tokens INTEGER NOT NULL,
      cache_read_tokens INTEGER NOT NULL,
      cache_write_5m_tokens INTEGER NOT NULL,
      cache_write_1h_tokens INTEGER NOT NULL,
      cache_write_unknown_tokens INTEGER NOT NULL,
      output_tokens INTEGER NOT NULL,
      cost_usd REAL,
      cost_input_usd REAL,
      cost_cache_read_usd REAL,
      cost_cache_write_usd REAL,
      cost_output_usd REAL,
      cost_basis TEXT NOT NULL,
      codex_credits REAL,
      price_version TEXT NOT NULL,
      imported_at TEXT NOT NULL,
      PRIMARY KEY (provider, response_id)
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_llm_usage_responses_date
      ON llm_usage_responses(usage_date);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_llm_usage_responses_session
      ON llm_usage_responses(provider, session_id);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_llm_usage_responses_price
      ON llm_usage_responses(price_version);)sql",
	R"sql(CREATE TABLE IF NOT EXISTS llm_inventory_snapshots (
      snapshot_date TEXT PRIMARY KEY,
      captured_at TEXT NOT NULL,
      skill_count INTEGER NOT NULL,
      memory_count INTEGER NOT NULL,
      genius_card_count INTEGER,
      judgment_log_count INTEGER NOT NULL,
      local_llms_json TEXT NOT NULL,
      source_errors_json TEXT NOT NULL
    );)sql",
};

}

void ensure_llm_usage_schema(Database& db) {
	run_statements(db, kCreate);
	//既存の行は 0 になり、今の読み取りで 1 度ずつ読み直される
	add_missing_columns(db, "llm_usage_sources", {
		{ "parser_version", "INTEGER NOT NULL DEFAULT 0" },
	});
	add_missing_columns(db, "llm_usage_responses", {
		{ "project_key", "TEXT" },
		{ "project_name", "TEXT" },
		{ "project_source", "TEXT" },
	});
	db.exec("CREATE INDEX IF NOT EXISTS idx_llm_usage_responses_project ON llm_usage_responses(project_key, usage_date)");
	db.exec("CREATE INDEX IF NOT EXISTS idx_llm_usage_responses_source_time ON llm_usage_responses(source_path, occurred_ms)");
}

}
