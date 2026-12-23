// 活動の記録・稼働の記録・外から届く記録の届き具合
import { daysAgo, inUtc, makeRandom, sqlTime } from '../lib/samples.mjs';

export const env = {};
const DAY = '2026-03-05';

export function seed(db) {
  const random = makeRandom(5);
  const event = db.prepare('INSERT INTO activity_events (kind, occurred_at, source, ref_id, content, metadata_json, ingested_at) VALUES (?, ?, ?, ?, ?, ?, ?)');
  const kinds = ['git_commit', 'claude_code_prompt', 'task_done', 'goal_done', 'discord_voice', '昔の種類'];
  for (let i = 0; i < 1300; i++) {
    const at = Date.parse(`${DAY}T00:00:00Z`) + random.int(48 * 3600) * 1000 - 12 * 3_600_000;
    event.run(random.pick(kinds), i % 2 ? new Date(at).toISOString() : sqlTime(at), 'repo', i % 3 ? `ref${i}` : null, `内容 ${i}`, random.pick([null, '{"a":1.50,"2":"x","1":null}', '壊れた', '[1,2]', '"文字"', '']), '2026-03-06 00:00:00');
  }
  const server = db.prepare('INSERT INTO server_events (type, occurred_at, ended_at, duration_ms, details_json) VALUES (?, ?, ?, ?, ?)');
  server.run('start', `${DAY}T14:59:59.000Z`, null, null, '{"pid":1}');
  server.run('downtime', `${DAY}T14:00:00.000Z`, `${DAY}T15:30:00.000Z`, 5_400_000, '{"reason":"inferred"}');
  server.run('restart', '2026-03-01T00:00:00.000Z', '2026-03-09T00:00:00.000Z', 1, null);
  server.run('stop', `${DAY}T23:30:00.000Z`, null, null, '{oops');
  const visit = db.prepare('INSERT INTO visit_events (url, domain, visited_at, source, device_label, device_os) VALUES (?, ?, ?, ?, ?, ?)');
  const fix = db.prepare('INSERT INTO gps_locations (device_id, recorded_at, lat, lon) VALUES (?, ?, 35, 139)');
  for (let i = 0; i < 60; i++) {
    const at = daysAgo(random.next() * 12);
    visit.run(`dns://d${i}.test`, `d${i}.test`, sqlTime(at), random.pick(['dns', 'sni', 'browser', null]), random.pick(['PC', '電話', null]), random.pick(['windows', null]));
    fix.run(random.pick(['p1', 'p2', null]), i % 2 ? sqlTime(at) : new Date(at).toISOString());
  }
}

const post = (body, extra = {}) => ({ method: 'POST', path: '/api/activity/event', body, ...extra });
// Node 版は起動したことを自分で書く (C++ 版は B4)
const withoutOwnStart = (body) => ({ ...body, items: body.items.filter((item) => item.details?.pid === 1 || item.details?.pid === undefined) });
const reads = [
  { path: '/api/activity/events' },
  ...['limit=5', 'limit=0', 'limit=abc', 'limit=1e9', 'limit=-1', 'limit=2.5', 'kind=git_commit', 'kind=goal_done', 'kind=nothing&limit=3', 'kind=', 'kind=discord_voice&limit=7'].map((query) => ({ path: `/api/activity/events?${query}` })),
  ...['', '&limit=10', '&limit=10&offset=10', '&limit=-1&offset=-5', '&limit=1e9', '&limit=2.5', '&offset=1.5', '&offset=99999', '&kind=git_commit', '&kind=goal_done', '&limit=x&offset=y'].map((query) => ({ path: `/api/activity/events?date=${DAY}${query}` })),
  { path: '/api/activity/events?date=2020-01-01' },
  { path: '/api/activity/events?date=x' },
  { path: '/api/activity/events?date=' },
  { path: '/api/events', intended: withoutOwnStart },
  { path: '/api/events?limit=-1', intended: withoutOwnStart },
  { path: '/api/events?limit=x', intended: withoutOwnStart },
  { path: '/api/events?limit=1.5' },
  { path: `/api/worklog/server-events?date=${DAY}` },
  { path: '/api/worklog/server-events?date=2026-03-06' },
  { path: '/api/worklog/server-events?date=2026-03-09' },
  { path: '/api/worklog/server-events?date=2026-03-07' },
  { path: '/api/worklog/server-events' },
  { path: '/api/worklog/server-events?date=2026-3-7' },
  // heartbeat.json を書くのは B4
  { path: '/api/uptime', mask: ['heartbeat'] },
  { path: '/api/external/stats' },
];
export const requests = [
  ...reads,
  // server/hooks/post-commit.mjs と claude-code-prompt.mjs が送る形
  post({ kind: 'git_commit', occurred_at: '2026-03-05T09:00:00+09:00', source: 'LUDIARS/Memoria', ref_id: 'abc123', content: '直し\n\n本文', metadata: { branch: 'main', files: 3, 10: 'b', 9: 'a' } }),
  post({ kind: 'git_commit', ref_id: 'abc123', content: '同じもの' }, { note: '二度目は入らない' }),
  post({ kind: 'claude_code_prompt', source: 'x'.repeat(600), ref_id: 'r'.repeat(300), content: 'あ😀'.repeat(2000), metadata: [1, 'a', null] }),
  post({ kind: 'codex_prompt', occurred_at: '', source: 5, ref_id: null, content: {}, metadata: 'x' }),
  post({ kind: 'gemini_prompt', occurred_at: 'いつか', metadata: {} }),
  post({ kind: ['git_commit'], ref_id: 'array' }),
  post({ kind: 'task_done' }), post({ kind: 5 }), post({ kind: true }), post({ kind: null }), post({ kind: { a: 1 } }), post({}), post('[]'), post('"x"'), post('壊れた'), post(''),
  { path: '/api/activity/events?limit=8' },
];
export const variants = [
  inUtc({ seed, requests: reads }),
  { name: 'empty', seed: () => {}, requests: [{ path: '/api/external/stats' }, { path: '/api/activity/events' }, { path: `/api/activity/events?date=${DAY}` }] },
  { name: 'ingest-key', seed: (db) => db.exec("INSERT INTO app_settings (key, value) VALUES ('locations.ingest_key', '  ')"), requests: [{ path: '/api/external/stats' }] },
  { name: 'ingest-key-env', env: { LOCATIONS_INGEST_KEY: 'k' }, seed: () => {}, requests: [{ path: '/api/external/stats' }] },
];
