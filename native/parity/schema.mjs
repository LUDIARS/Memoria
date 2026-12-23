// DB の用意 (migrate) が Node 版と同じ形になるかを比べる。
//   node native/parity/schema.mjs --native <memoria-server> [--server <server ディレクトリ>]
// 1. 空の data から: Node を起動して作らせた DB と、memoria-server migrate が作った DB
// 2. 古い DB から: 後から足された列を落とした同じ DB を、それぞれに引き上げさせた結果
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { cpSync, mkdirSync, mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';

import { diffShapes, openWith, readShape } from './lib/db-shape.mjs';
import { startNodeServer } from './lib/servers.mjs';

// 初めの版の後に足された列。古い DB を作るために落とす。
// word_clouds.origin_bookmark_id・transit_rides.gps_end_id・tasks.due_at が無い DB は、Node 版でも先に索引を作ろうとして起動できないので入れていない
const ADDED_COLUMNS = {
  bookmarks: ['last_accessed_at', 'access_count', 'owner_user_id', 'owner_user_name', 'shared_at', 'shared_origin'],
  dig_sessions: ['preview_json', 'theme', 'raw_results_json', 'origin_kind', 'origin_repo', 'origin_date', 'origin_file',
    'owner_user_id', 'owner_user_name', 'shared_at', 'shared_origin'],
  dictionary_entries: ['owner_user_id', 'owner_user_name', 'shared_at', 'shared_origin'],
  diary_entries: ['work_content', 'highlights', 'work_minutes'],
  work_locations: ['wifi_ssids', 'is_home', 'radius_m'],
  gps_locations: ['samples_count', 'samples_first_at', 'place_name', 'place_address', 'place_source', 'place_resolved_at'],
  transit_rides: ['detected_from_gps', 'gps_start_id', 'max_speed_kmh'],
  repo_watch: ['ci_status', 'ci_conclusion', 'ci_url', 'ci_workflow_name', 'ci_run_at'],
  domain_catalog: ['site_name', 'can_do', 'notes', 'user_edited', 'domain_private'],
  visit_events: ['device_label', 'device_os', 'source'],
  implementation_notes: ['shared_at', 'shared_origin', 'attachment_type', 'attachment_value'],
  tasks: ['creator_type', 'share_actio', 'shared_at', 'shared_origin', 'category', 'kind'],
  agent_runs: ['model', 'mode', 'concordia_session_id'],
  meals: ['additions_json', 'nutrients_json'],
  ai_articles: ['tags'],
  rss_articles: ['ai_summary'],
  llm_usage_sources: ['parser_version'],
  llm_usage_responses: ['project_key', 'project_name', 'project_source'],
  dev_throughput_daily: ['code_additions'],
  blackbox_decisions: ['shadow_json'],
};

const { values: args } = parseArgs({ options: { native: { type: 'string' }, server: { type: 'string' } } });
assert(args.native, '--native <memoria-server> が要ります');
const native = resolve(args.native);
const serverDir = resolve(args.server ?? join(dirname(fileURLToPath(import.meta.url)), '..', '..', 'server'));
const open = openWith(serverDir);
const work = mkdtempSync(join(tmpdir(), 'memoria-parity-schema-'));

async function nodeMigrate(dataDir) {
  const server = await startNodeServer({ serverDir, dataDir });
  try {
    // LINE の中継の表だけは起動時ではなく、初めて使うときに作られる (C++ 版は起動時に作る)
    const res = await fetch(`${server.base}/api/line/relay`);
    assert.equal(res.status, 200);
    // Actio のタスク番号の表も、初めてタスクを引くときに作られる (Actio の設定が無いので、要求そのものは失敗する)
    assert.equal((await fetch(`${server.base}/api/tasks/1`, { method: 'DELETE' })).status, 500);
  } finally { await server.stop(); }
  // Node は DB を閉じずに終わるので、WAL の中身を本体のファイルへ移しておく (ファイルを写すため)
  const db = open(join(dataDir, 'memoria.db'));
  try { db.pragma('wal_checkpoint(TRUNCATE)'); } finally { db.close(); }
}

function shapeOf(dataDir) {
  const db = open(join(dataDir, 'memoria.db'), { readonly: true });
  try { return readShape(db); } finally { db.close(); }
}

function compare(title, nodeDir, nativeDir) {
  const expected = shapeOf(nodeDir);
  const differences = diffShapes(expected, shapeOf(nativeDir));
  console.log(`${differences.length === 0 ? 'ok  ' : 'FAIL'} ${title}: ${expected.size} 件を比較、違い ${differences.length} 件`);
  for (const line of differences) console.log(line);
  return differences.length;
}

/** 後から足された列と、それを使う索引・トリガーを落とす。行も 1 つずつ入れておき、既定値の入り方も比べられるようにする。 */
function makeOld(path) {
  const db = open(path);
  try {
    db.pragma('foreign_keys = OFF');
    for (const { name } of db.prepare("SELECT name FROM sqlite_schema WHERE type = 'trigger'").all()) db.exec(`DROP TRIGGER ${name}`);
    for (const [table, columns] of Object.entries(ADDED_COLUMNS)) {
      for (const { name, sql } of db.prepare("SELECT name, sql FROM sqlite_schema WHERE type = 'index' AND tbl_name = ? AND sql IS NOT NULL").all(table)) {
        if (columns.some((column) => new RegExp(`\\b${column}\\b`).test(sql))) db.exec(`DROP INDEX ${name}`);
      }
      for (const column of columns) db.exec(`ALTER TABLE ${table} DROP COLUMN ${column}`);
    }
    db.exec(`
      DELETE FROM clever_search_sources;
      INSERT INTO bookmarks (id, url, title, html_path, status) VALUES (1, 'https://example.com/old', '古いしおり', 'old.html', 'done');
      INSERT INTO bookmark_categories (bookmark_id, category) VALUES (1, '昔');
      INSERT INTO tasks (id, title) VALUES (1, '古いタスク');
      INSERT INTO diary_entries (date, summary, status) VALUES ('2025-01-02', '古い日記', 'done');
    `);
  } finally { db.close(); }
}

const ROW_QUERIES = [
  'SELECT * FROM bookmarks', 'SELECT * FROM tasks', 'SELECT * FROM actio_task_ids', 'SELECT * FROM diary_entries',
  'SELECT source_type, source_id, report_category, title, content, occurred_at, source_subtype FROM clever_search_sources ORDER BY source_type, source_id',
  "SELECT rowid FROM clever_search_fts WHERE clever_search_fts MATCH '\"しおり\"'",
];

function compareRows(nodeDir, nativeDir) {
  const read = (dir) => {
    const db = open(join(dir, 'memoria.db'), { readonly: true });
    try { return ROW_QUERIES.map((sql) => db.prepare(sql).all()); } finally { db.close(); }
  };
  const expected = read(nodeDir);
  assert(expected.every((rows) => rows.length > 0), '比べる行が無い');
  assert.deepEqual(read(nativeDir), expected);
  console.log(`ok   古い DB の行: ${ROW_QUERIES.length} 個の問い合わせが一致`);
}

let failures = 0;
try {
  const dir = (name) => join(work, name);
  for (const name of ['fresh-node', 'fresh-native', 'old-node', 'old-native']) mkdirSync(dir(name));

  await nodeMigrate(dir('fresh-node'));
  execFileSync(native, ['migrate', '--data', dir('fresh-native')]);
  failures += compare('空の data から', dir('fresh-node'), dir('fresh-native'));

  cpSync(join(dir('fresh-node'), 'memoria.db'), join(dir('old-node'), 'memoria.db'));
  makeOld(join(dir('old-node'), 'memoria.db'));
  cpSync(join(dir('old-node'), 'memoria.db'), join(dir('old-native'), 'memoria.db'));
  await nodeMigrate(dir('old-node'));
  execFileSync(native, ['migrate', '--data', dir('old-native')]);
  failures += compare('古い DB から', dir('old-node'), dir('old-native'));
  compareRows(dir('old-node'), dir('old-native'));
} finally {
  rmSync(work, { recursive: true, force: true });
}
process.exitCode = failures === 0 ? 0 : 1;
