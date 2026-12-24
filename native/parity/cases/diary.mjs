// 日記の材料: 1 日の集計・しおりとディグの一覧・メモ・外部節・設定・週報の読み出しと、大きな列をファイルへ出す移行
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

import { addInputColumn, DAYS, seedDays, seedProfile } from '../lib/day-samples.mjs';
import { refused } from '../lib/compare.mjs';

const [FIRST, SPRING, LAST] = DAYS;
const LISTS = ['', '?limit=3', '?limit=3&offset=2', '?limit=0&offset=-4', '?limit=-1', '?limit=-2&offset=1', '?limit=999', '?limit=x&offset=y', '?offset=100000', '?limit=0x2'];
const days = [...DAYS, '2026-03-06', '2026-03-10', '2026-03-11', '1999-01-01'];

const readDays = days.map((day) => ({ path: `/api/diary/${day}` }));
const lists = [FIRST, SPRING].flatMap((day) => [
  ...LISTS.flatMap((page) => [{ path: `/api/diary/${day}/bookmarks${page}` }, { path: `/api/diary/${day}/digs${page}` }]),
  ...['?kind=accessed', '?kind=accessed&limit=4&offset=3', '?kind=other', '?limit=2.5', '?kind=accessed&offset=1.5'].map((page) => ({ path: `/api/diary/${day}/bookmarks${page}` })),
  ...['?limit=2.5&offset=1.5', '?limit=1e3&offset=1e999'].map((page) => ({ path: `/api/diary/${day}/digs${page}` })),
]);
const misshapen = [
  '/api/diary/2026-3-7', '/api/diary/2026-02-30', '/api/diary/2026-13-99', '/api/diary/%E4%BB%8A%E6%97%A5', '/api/diary/x/bookmarks', '/api/diary/x/digs', '/api/diary/2026-03-07/none', '/api/diary/',
].map((path) => ({ path }));

const notes = [
  { method: 'PATCH', path: `/api/diary/${FIRST}`, body: { notes: 'メモ\n2 行目' } },
  { method: 'PATCH', path: `/api/diary/${FIRST}`, body: { notes: 5 } },
  { method: 'PATCH', path: `/api/diary/${FIRST}`, body: { notes: '' } },
  { method: 'PATCH', path: '/api/diary/2026-02-01', body: { notes: '新しい行' } },
  { method: 'PATCH', path: '/api/diary/2026-02-02', body: {}, note: '行が無い' },
  { method: 'PATCH', path: '/api/diary/2026-02-02', body: '{broken' },
  { method: 'PATCH', path: '/api/diary/2026-02-02', body: [1] },
  { method: 'PATCH', path: '/api/diary/x', body: { notes: 'x' } },
  { path: `/api/diary/${FIRST}` },
];
const months = ['', '?month=2026-03', '?month=2026-02', '?month=2024-02', '?month=2026-13', '?month=2026-00', '?month=0004-02', '?month=0000-02', '?month=2026-3', '?month='];
const readMonths = months.flatMap((month) => [{ path: `/api/diary${month}` }, { path: `/api/weekly${month}` }]);
const weeks = ['2026-03-02', '2026-03-08', '2026-03-09', '2026-03-01', '2026-02-30', '2026-06-01', '2026-12-31', '2027-01-01', '2026-13-01', '2026-01-32', '2026-1-1', 'x'].map((start) => ({ path: `/api/weekly/${start}` }));

const section = (day, source) => `/api/diary/${day}/sections/${source}`;
const good = { title: '今日のゴール', markdown: '- できた\n- まだ' };
const gate = (headers) => ['PUT', 'DELETE'].map((method) => ({ method, path: section(LAST, 'gate'), headers, body: method === 'PUT' ? good : undefined, note: JSON.stringify(headers) }));
const sections = [
  { method: 'PUT', path: section(FIRST, 'concordia'), body: good },
  { method: 'PUT', path: section(FIRST, 'a-1'), body: { title: ' 前後の空白 ', markdown: '本文 ', extra: 1 } },
  { method: 'PUT', path: section(FIRST, 'concordia'), body: { ...good, title: '書き直し' } },
  { method: 'PUT', path: section(SPRING, 'concordia'), body: good },
  ...[{}, [], '{broken', 'null', { title: 5, markdown: 'x' }, { title: '　', markdown: 'x' }, { title: 'x' }, { title: 'x', markdown: '\n' }, { title: '題'.repeat(200), markdown: 'x' }, { title: '題'.repeat(201), markdown: 'x' },
    { title: '😀'.repeat(101), markdown: 'x' }, { title: 'x', markdown: 'a'.repeat(200 * 1024) }, { title: 'x', markdown: 'あ'.repeat(68_267) }]
    .map((body, i) => ({ method: 'PUT', path: section(LAST, 'big'), body, note: `本文 ${i}` })),
  ...['Upper', 'a_b', 'a'.repeat(64), 'a'.repeat(65), '%20', '%E6%97%A5%E8%A8%98'].map((source) => ({ method: 'PUT', path: section(LAST, source), body: good })),
  { method: 'PUT', path: section('2026-3-1', 'x'), body: good },
  ...[{ 'sec-fetch-site': 'same-origin' }, { 'sec-fetch-site': 'none' }, { 'sec-fetch-site': '' }].flatMap(gate), ...[{ 'sec-fetch-site': 'cross-site' }, { origin: 'https://evil.test' }, { host: 'evil.test' }].flatMap(gate).map(refused),
  { path: `/api/diary/${FIRST}/sections` }, { path: `/api/diary/${LAST}/sections` }, { path: '/api/diary/2026-01-01/sections' }, { path: '/api/diary/x/sections' },
  { path: section(FIRST, 'concordia') }, { path: section(FIRST, 'none') }, { path: section(FIRST, 'NG') }, { path: section('x', 'concordia') },
  { method: 'DELETE', path: section(FIRST, 'a-1') }, { method: 'DELETE', path: section(FIRST, 'a-1') }, { method: 'DELETE', path: section(FIRST, 'NG') },
];
const removals = [
  { method: 'DELETE', path: `/api/diary/${SPRING}`, note: '外部節も消える' },
  { path: `/api/diary/${SPRING}/sections` }, { path: `/api/diary/${SPRING}` }, { path: `/api/diary/${FIRST}/sections` },
  { method: 'DELETE', path: '/api/diary/nothing' }, { method: 'DELETE', path: '/api/weekly/2026-03-02' }, { method: 'DELETE', path: '/api/weekly/nothing' }, { path: '/api/weekly/2026-03-02' },
];
const settings = [
  { path: '/api/diary/settings' },
  { method: 'POST', path: '/api/diary/test-github', note: '鍵が無い' },
  { method: 'POST', path: '/api/diary/settings', body: { github_token: 'dummy-token', github_user: '人', github_repos: 'o/x' } }, { path: '/api/diary/settings' },
  { method: 'POST', path: '/api/diary/settings', body: { github_token: 5, github_user: '別の人' } }, { path: '/api/diary/settings' },
  { method: 'POST', path: '/api/diary/settings', body: { github_token: '' } }, { path: '/api/diary/settings' },
  { method: 'POST', path: '/api/diary/settings', body: '{broken' }, { method: 'POST', path: '/api/diary/settings', body: [] },
];

const METRICS = { total_events: 3, hourly_visits: [0, 1.5], text: '途中で切れた絵文字 \ud83d', nested: { '10': 'a', '2': 'b', z: null } };
const COMMITS = { commits: [{ repo: 'o/a', sha: '0123456', message: '直し' }], fetched_at: '2026-01-02T00:00:00.000Z' };

// 古い版が DB の列に入れていた行と、途中で止まったときに残るファイル
function seedOldColumns(db, dir) {
  const entry = db.prepare(`INSERT INTO diary_entries (date, summary, status, work_minutes, metrics_json, github_commits_json, updated_at) VALUES (?, '要約', 'done', 120, ?, ?, '2026-01-02 03:04:05')`);
  const metrics = JSON.stringify(METRICS);
  const commits = JSON.stringify(COMMITS, null, 2);
  entry.run(FIRST, metrics, commits);
  entry.run(SPRING, metrics, null);
  entry.run(LAST, null, commits);
  entry.run('2026-01-01', '{broken', '');
  entry.run('2026-01-02', '', null);
  entry.run('2026-01-03', null, null);
  entry.run('2026-01-04', 'null', '[1, 2.50, 1e21]');
  entry.run('2026-01-05', metrics, null);
  entry.run('2026-01-06', null, commits);
  entry.run('2026-01-07', null, null);
  entry.run('2026-01-08', null, commits);
  const files = join(dir, 'diary');
  mkdirSync(files);
  const file = (day, text) => writeFileSync(join(files, `${day}.json`), text);
  file('2026-01-05', JSON.stringify({ metrics: METRICS })); // 前の回に、ファイルまで書けていた
  file('2026-01-06', JSON.stringify({ metrics: { kept: true }, other: [1] }));
  file('2026-01-07', JSON.stringify({ metrics: { only: 'file' }, github_commits: null }));
  file('2026-01-08', '{"metrics": {"half"');
}
const migrated = ['2026-01-01', '2026-01-02', '2026-01-03', '2026-01-04', '2026-01-05', '2026-01-06', '2026-01-07', '2026-01-08'];
const readMigrated = migrated.flatMap((day) => [{ path: `/api/diary/${day}` }, { method: 'PATCH', path: `/api/diary/${day}`, body: {}, note: '大きな列も返る' }]);
const changeMigrated = [{ method: 'PATCH', path: '/api/diary/2026-01-06', body: { notes: 'メモだけ' } }, { method: 'DELETE', path: '/api/diary/2026-01-07' }];

function seedWeeks(db) {
  const report = db.prepare("INSERT INTO weekly_reports (week_start, week_end, month, week_in_month, summary, github_summary_json, status, error, created_at, updated_at) VALUES (?, ?, ?, ?, ?, ?, 'done', NULL, '2026-03-09 00:00:00', '2026-03-09 00:00:00')");
  report.run('2026-03-09', '2026-03-15', '2026-03', 2, null, '{broken');
  report.run('2026-03-02', '2026-03-08', '2026-03', 1, '週報', '{"repos":[],"total":0}');
}
function seedRepos(db) {
  const repo = db.prepare("INSERT INTO repo_watch (provider, owner, name, html_url, sort_order) VALUES (?, 'o', ?, ?, ?)");
  [['github', 'two', 2], ['gitlab', 'elsewhere', 0], ['github', 'one', 1]].forEach(([provider, name, order]) => repo.run(provider, name, `https://x.test/${name}`, order));
}

export const namedFiles = ['diary'];
export function seed(db, dir) {
  seedDays(db, 400);
  seedProfile(db);
  seedOldColumns(db, dir);
  seedWeeks(db);
  seedRepos(db);
}
export const requests = [...readMigrated, ...readDays, ...lists, ...misshapen, ...readMonths, ...weeks, ...notes, ...sections, ...settings, ...changeMigrated, ...removals];

const reading = [...readDays, ...lists];
const profile = (values) => (db) => { seedDays(db, 60, 3); seedProfile(db, values); };
const body = { 'user.age': '41.5', 'user.sex': 'female', 'user.weight_kg': '-.5e1', 'user.height_cm': ' 150 cm' };
export const variants = [
  { name: 'utc', env: { TZ: 'UTC' }, seed, requests: reading },
  { name: 'new-york', env: { TZ: 'America/New_York' }, seed, requests: reading },
  { name: 'empty', seed: addInputColumn, requests: [...reading, ...readMonths, { path: '/api/diary/settings' }] },
  { name: 'many', seed: (db) => { seedDays(db, 40_000, 9); seedProfile(db); }, requests: reading },
  { name: 'female', seed: profile(body), requests: readDays },
  { name: 'odd-activity', seed: profile({ ...body, 'user.activity_level': '座りがち', 'user.sex': 'MALE' }), requests: readDays },
  { name: 'half-profile', seed: profile({ ...body, 'user.height_cm': '高い' }), requests: readDays },
  { name: 'no-sex', seed: profile({ ...body, 'user.sex': 'x', 'user.age': 'Infinity' }), requests: readDays },
  { name: 'settings-env', env: { MEMORIA_GH_USER: 'env-user', MEMORIA_GH_TOKEN: 'env-token' }, seed: () => {}, requests: settings.filter((item) => !item.path.endsWith('test-github')) },
  { name: 'broken-digs', seed: (db) => {
    addInputColumn(db);
    const dig = db.prepare("INSERT INTO dig_sessions (query, status, created_at, result_json) VALUES ('x', 'done', ?, ?)");
    [{ sources: 'text' }, { sources: { length: 1 } }, { sources: [null] }, { summary: 5 }, { sources: 0 }, { sources: false }, { sources: [{ snippet: 7 }] }].forEach((result, i) => dig.run(`2026-04-0${i + 1} 03:00:00`, JSON.stringify(result)));
  }, requests: [1, 2, 3, 4, 5, 6, 7].flatMap((day) => [{ path: `/api/diary/2026-04-0${day}/digs` }, { path: `/api/diary/2026-04-0${day}` }]) },
];
