// Domain: persistence
//リポジトリの監視
#include "db/schema/schema.hpp"
#include "db/schema/statements.hpp"

namespace memoria::server::db {

namespace {

constexpr const char* kCreate[] = {
	//ウォッチ対象のソース管理リポジトリ。 PR / Issue / デフォルトブランチの
	//最終更新を一覧するためのレジストリ。 内部ビューアは持たず、 表示は
	//すべて元のホスティング先 (GitHub 等) へリンクするだけ。
	//provider は将来 GitHub 以外 (gitlab / bitbucket / gitea ...) を足す
	//ための拡張点 (現状は 'github' のみ実装)。
	//各 *_count / last_commit_* / fetched_at / fetch_error はホスティング先
	//API レート制限を避けるための直近フェッチのキャッシュ。 表示は常に
	//このキャッシュから行い、 refresh で明示的に取り直す。
	R"sql(CREATE TABLE IF NOT EXISTS repo_watch (
      id                  INTEGER PRIMARY KEY AUTOINCREMENT,
      provider            TEXT NOT NULL DEFAULT 'github',
      owner               TEXT NOT NULL,
      name                TEXT NOT NULL,
      html_url            TEXT NOT NULL,
      default_branch      TEXT,
      open_pr_count       INTEGER,
      open_issue_count    INTEGER,
      last_commit_sha     TEXT,
      last_commit_message TEXT,
      last_commit_url     TEXT,
      last_commit_at      TEXT,
      fetched_at          TEXT,
      fetch_error         TEXT,
      sort_order          INTEGER NOT NULL DEFAULT 0,
      created_at          TEXT NOT NULL DEFAULT (datetime('now')),
      UNIQUE(provider, owner, name)
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_repo_watch_sort ON repo_watch(sort_order, id);)sql",
	//repo_watch の各リポについて、 直近フェッチ時の open PR / Issue を最大 50 件まで
	//キャッシュする。 一覧上には top 5 を updated_at DESC で表示、 「more」 で
	//50 件まで展開する。 表示時に外部リンクへ飛ばすだけなので body 等は保持しない。
	R"sql(CREATE TABLE IF NOT EXISTS repo_watch_items (
      id         INTEGER PRIMARY KEY AUTOINCREMENT,
      repo_id    INTEGER NOT NULL REFERENCES repo_watch(id) ON DELETE CASCADE,
      kind       TEXT NOT NULL,                   -- 'pr' | 'issue'
      number     INTEGER NOT NULL,
      title      TEXT NOT NULL,
      html_url   TEXT NOT NULL,
      state      TEXT,                            -- 'open' | 'closed' (現状 open のみ取得)
      author     TEXT,
      updated_at TEXT,                            -- ISO8601
      fetched_at TEXT NOT NULL DEFAULT (datetime('now')),
      UNIQUE(repo_id, kind, number)
    );)sql",
	R"sql(CREATE INDEX IF NOT EXISTS idx_repo_watch_items_recent
      ON repo_watch_items(repo_id, updated_at DESC);)sql",
};

}

void ensure_repo_watch_schema(Database& db) {
	run_statements(db, kCreate);
	//CI (GitHub Actions の最新の run) の控え
	add_missing_columns(db, "repo_watch", {
		{ "ci_status", "TEXT" },
		{ "ci_conclusion", "TEXT" },
		{ "ci_url", "TEXT" },
		{ "ci_workflow_name", "TEXT" },
		{ "ci_run_at", "TEXT" },
	});
}

}
