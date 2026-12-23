// 性格の傾向を外へ渡す口: 設定・鍵の発行と取り消し・渡す値。タスクは偽の Actio から読む
import { createHash } from 'node:crypto';
import { createServer } from 'node:http';
import { once } from 'node:events';

import { makeRandom } from '../lib/samples.mjs';

const DAY_MS = 86_400_000;
const TOKEN = 'the-token';
const hash = (token) => createHash('sha256').update(token).digest('hex');
const later = (days) => new Date(Date.now() + days * DAY_MS).toISOString();
const KEYS = { 'personality_share.token_hash': hash(TOKEN), 'personality_share.issued_at': '2026-01-01T00:00:00.000Z', 'personality_share.expires_at': later(1) };
const ON = { 'features.external_share.voluptas_personality.enabled': '1' };

const status = { path: '/api/personality-export/status' };
const change = (body) => ({ method: 'PATCH', path: '/api/personality-export/settings', body });
const share = (authorization, note) => ({ path: '/api/external/personality-features', headers: authorization === undefined ? {} : { authorization }, note });
const good = share(`Bearer ${TOKEN}`);
const issue = { method: 'POST', path: '/api/personality-export/token', rewrite: (body) => body.replace(/"token":"[\w-]{43}"/, '"token":"<鍵>"').replace(/"expiresAt":"([^"]+)"/, (_, at) => `"expiresAt":"${Math.abs(Date.parse(at) - Date.now() - 30 * DAY_MS) < 60_000 ? '<30 日後>' : at}"`) };
const maskExpiry = (item) => ({ ...item, rewrite: issue.rewrite });
const REQUESTS = [
  status, share(), good, issue, ...['{oops', 'null', '[]', {}, { enabled: 1 }, { enabled: 'true' }].map(change), change({ enabled: true }), share(), share('Bearer x'), good, issue, maskExpiry(status), good, issue, { method: 'DELETE', path: '/api/personality-export/token' }, status, change({ enabled: false }), status,
  { ...status, headers: { origin: 'https://evil.test' } },
];

const random = makeRandom(20261227);
const at = (daysBack) => new Date(Date.now() - daysBack * DAY_MS).toISOString();
/** 直近 90 日の前後にばらまいた行。境目の前後 1 時間は、2 つの本体の動いた時刻の差で割れるので避ける */
const days = () => [random.next() * 89.9, random.next() * 89.9, 90.1 + random.next() * 5, -0.1][random.int(20) === 0 ? 2 + random.int(2) : random.int(2)];
function material({ tasks, activities, diaries, discord = true, hours }) {
  const kinds = ['git_commit', 'claude_code_prompt', ...discord ? ['discord_message', 'discord_presence', 'discord_voice', 'discord_reaction', 'discord_other'] : []];
  const task = (index) => ({
    id: `t-${index}`, title: `秘密の題名 ${index}`, description: '秘密の中身', status: random.pick(['open', 'in_progress', 'blocked', 'done', 'cancelled']), kind: random.pick(['task', 'goal']), creatorType: 'human', deadline: random.pick([null, '2026-01-02', '']),
    category: random.pick([null, '', ' , ', '開発', '開発, 設計', 'a,b,,a', ' 生活 ']), createdAt: at(days()), updatedAt: at(0), pluginId: null, pluginRef: null, pluginPayload: random.int(5) === 0 ? { memoria: { created_at: random.pick([at(100), at(3), '壊れた時刻']) } } : null,
  });
  return {
    tasks: Array.from({ length: tasks }, (_, index) => task(index)),
    seed: (db) => {
      const event = db.prepare('INSERT INTO activity_events (kind, occurred_at, content) VALUES (?, ?, ?)');
      for (let index = 0; index < activities; index += 1) {
        const time = new Date(Date.now() - days() * DAY_MS);
        if (hours) time.setUTCHours(random.pick(hours));
        event.run(random.pick(kinds), random.int(20) === 0 ? '読めない時刻' : time.toISOString(), '秘密');
      }
      const diary = db.prepare("INSERT OR IGNORE INTO diary_entries (date, status, work_minutes, summary) VALUES (?, 'done', ?, '秘密')");
      for (let index = 0; index < diaries; index += 1) diary.run(at(random.int(100)).slice(0, 10), random.pick([null, 0, -5, 30, 60.5, 480, 480, 481, random.int(600)]));
    },
  };
}

async function startActio(tasks) {
  const calls = [];
  const server = createServer((req, res) => {
    calls.push(`${req.method} ${req.url}`);
    res.writeHead(200, { 'content-type': 'application/json' }).end(JSON.stringify({ tasks }));
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  const unpaired = () => (calls.length % 2 === 0 ? [] : [`Actio への要求が ${calls.length} 回`]);
  return { base: `http://127.0.0.1:${server.address().port}`, unpaired, stop: () => { server.closeAllConnections(); server.close(); } };
}

const scenario = ({ name, settings = {}, requests, env, ...amounts }) => ({
  name,
  setup: async () => {
    const { tasks, seed } = material({ tasks: 0, activities: 0, diaries: 0, ...amounts });
    const actio = await startActio(tasks);
    return {
      requests, env: env ?? { ACTIO_URL: actio.base }, check: actio.unpaired, stop: async () => actio.stop(),
      seed: (db) => {
        for (const [key, value] of Object.entries(settings)) db.prepare('INSERT INTO app_settings (key, value) VALUES (?, ?)').run(key, value);
        seed(db);
      },
      // 発行した鍵のハッシュと期限は、2 つの本体で違う
      fixRow: (table, row) => (table === 'app_settings' && row.key.startsWith('personality_share.') ? { ...row, value: typeof row.value } : row),
    };
  },
});
const shared = (name, more) => scenario({ name, settings: { ...ON, ...KEYS }, requests: [good], ...more });

export const setup = scenario({ requests: REQUESTS, settings: KEYS }).setup;
export const variants = [
  ...Array.from({ length: 6 }, (_, index) => shared(`mixed-${index}`, { tasks: 5 + random.int(200), activities: 20 + random.int(300), diaries: 5 + random.int(90), discord: index % 3 !== 0, hours: index % 2 ? [9, 10, 11] : undefined })),
  shared('nothing', {}), shared('few', { tasks: 4, activities: 15, diaries: 3 }), shared('only-tasks', { tasks: 6 }), shared('only-diaries', { diaries: 60 }), shared('one-hour', { activities: 60, hours: [0] }), shared('many', { activities: 2500 }),
  scenario({ name: 'headers', settings: { ...ON, ...KEYS }, requests: [good, share(`Bearer  ${TOKEN} `), share(`bearer ${TOKEN}`), share(TOKEN), share('Bearer '), share(`Bearer ${TOKEN}x`)], tasks: 5 }),
  ...Object.entries({ expired: { 'personality_share.expires_at': later(-1) }, 'odd-expiry': { 'personality_share.expires_at': 'x' }, 'no-expiry': { 'personality_share.expires_at': '' }, 'odd-hash': { 'personality_share.token_hash': 'xyz' } }).map(([name, broken]) => scenario({ name, settings: { ...ON, ...KEYS, ...broken }, requests: [good, status].map((item) => ({ ...item, rewrite: (body) => body.replace(/"expiresAt":"2[^"]*"/, '"expiresAt":"<時刻>"') })) })),
  shared('no-actio', { env: {} }),
];
