// Domain: persistence
//タスク・目標の評価・作業の委託・タスクの確認
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	R"sql(CREATE TABLE IF NOT EXISTS tasks (
      id            INTEGER PRIMARY KEY AUTOINCREMENT,
      title         TEXT NOT NULL,
      details       TEXT,
      status        TEXT NOT NULL DEFAULT 'todo',
      kind          TEXT NOT NULL DEFAULT 'task',
      creator_type  TEXT NOT NULL DEFAULT 'human',
      due_at        TEXT,
      share_actio   INTEGER NOT NULL DEFAULT 0,
      shared_at     TEXT,
      shared_origin TEXT,
      category      TEXT,
      created_at    TEXT NOT NULL DEFAULT (datetime('now')),
      updated_at    TEXT NOT NULL DEFAULT (datetime('now'))
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_tasks_status_created
      ON tasks(status, created_at DESC);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_tasks_due
      ON tasks(due_at);)sql",
	//idx_tasks_kind は ALTER で kind カラムを足した後にしか作れないので、
	//migration block の末尾で作成する (下記 ALTER 群の直後を参照)。
	R"sql(CREATE TABLE IF NOT EXISTS goal_eval_logs (
      id           INTEGER PRIMARY KEY AUTOINCREMENT,
      goal_id      INTEGER NOT NULL,
      date         TEXT NOT NULL,
      status       TEXT NOT NULL,
      evaluated_at TEXT NOT NULL DEFAULT (datetime('now')),
      UNIQUE(goal_id, date)
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_goal_eval_logs_date
      ON goal_eval_logs(date DESC);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_goal_eval_logs_goal
      ON goal_eval_logs(goal_id, date DESC);)sql",
	R"sql(CREATE TABLE IF NOT EXISTS agent_projects (
      id             INTEGER PRIMARY KEY AUTOINCREMENT,
      name           TEXT NOT NULL,
      path           TEXT NOT NULL,
      rules          TEXT,
      default_agent  TEXT NOT NULL DEFAULT 'claude_code',
      created_at     TEXT NOT NULL DEFAULT (datetime('now')),
      updated_at     TEXT NOT NULL DEFAULT (datetime('now'))
    );)sql",
	R"sql(CREATE TABLE IF NOT EXISTS agent_runs (
      id             INTEGER PRIMARY KEY AUTOINCREMENT,
      task_id        INTEGER,
      project_id     INTEGER,
      agent          TEXT NOT NULL,
      model          TEXT,
      prompt         TEXT,
      status         TEXT NOT NULL DEFAULT 'pending',
      exit_code      INTEGER,
      log_path       TEXT,
      pid            INTEGER,
      summary        TEXT,
      started_at     TEXT NOT NULL DEFAULT (datetime('now')),
      finished_at    TEXT,
      mode           TEXT NOT NULL DEFAULT 'local',
      concordia_session_id TEXT
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_agent_runs_task
      ON agent_runs(task_id, started_at DESC);)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_agent_runs_status
      ON agent_runs(status);)sql",
	//タスク確認 (朝の Sonnet タスク棚卸し)。 同一プロジェクトの近いタスクの統合提案
	//(cluster) と完了していそうなタスクのクローズ提案 (completed) を pending で積む。
	//Spec: spec/feature/task-review.md
	R"sql(CREATE TABLE IF NOT EXISTS task_reviews (
      id          INTEGER PRIMARY KEY AUTOINCREMENT,
      kind        TEXT NOT NULL,                  -- 'cluster' | 'completed'
      project     TEXT,                           -- 所属プロジェクト(category)。cluster 用
      task_ids    TEXT NOT NULL,                  -- JSON number[]: 対象タスク id
      primary_id  INTEGER,                        -- cluster: 統合先 (代表) タスク id
      reason      TEXT NOT NULL,                  -- 提案理由 (人間向け短文)
      snapshot    TEXT NOT NULL,                  -- JSON [{id,title,status}]: 生成時スナップショット
      status      TEXT NOT NULL DEFAULT 'pending', -- 'pending' | 'applied' | 'dismissed'
      for_date    TEXT,                           -- 生成対象日 YYYY-MM-DD
      created_at  TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ','now')),
      applied_at  TEXT
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_task_reviews_status ON task_reviews(status, created_at DESC);)sql",
	//Actio のタスク番号と、外へ見せる番号の対応 (server/tasks/identity.ts)
	R"sql(CREATE TABLE IF NOT EXISTS actio_task_ids (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    actio_id TEXT UNIQUE
  ))sql",
};

}

void ensure_tasks_schema(Database& db) {
	run_statements(db, kCreate);
	add_missing_columns(db, "tasks", {
		{ "due_at", "TEXT" },
		{ "creator_type", "TEXT NOT NULL DEFAULT 'human'" },
		{ "share_actio", "INTEGER NOT NULL DEFAULT 0" },
		{ "shared_at", "TEXT" },
		{ "shared_origin", "TEXT" },
		{ "category", "TEXT" },
		{ "kind", "TEXT NOT NULL DEFAULT 'task'" },
	});
	//kind を足した後でないと作れない
	db.exec("CREATE INDEX IF NOT EXISTS idx_tasks_kind ON tasks(kind)");
	add_missing_columns(db, "agent_runs", {
		{ "model", "TEXT" },
		{ "mode", "TEXT NOT NULL DEFAULT 'local'" },
		{ "concordia_session_id", "TEXT" },
	});
	//手元にタスクを置いていた頃の番号を、Actio で新しく作られたタスクに振らない
	db.exec("INSERT OR IGNORE INTO actio_task_ids (id) SELECT id FROM tasks");
}

}
