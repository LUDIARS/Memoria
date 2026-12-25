// 日記と週報を作る: 4 段の仕事・LLM への依頼文・返事の読み方・GitHub の 1 日と 1 週間・起動時の積み直し
import { once } from 'node:events';
import { createServer } from 'node:http';

import { addInputColumn, DAYS, seedDays, seedProfile } from '../lib/day-samples.mjs';
import { ECHO_CLAUDE, NO_CLAUDE, replyMark, saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';
import { allJobsDone } from '../lib/waiting.mjs';

const shim = new URL('../fixtures/github-shim.mjs', import.meta.url).href;
const [FIRST, SPRING, LAST] = DAYS;
const QUIET = '2026-01-10';

// 前の仕事がどこまで進んだかで変わるので、続けて頼むときは待ちの数を比べない
const make = (day, body, note) => ({ method: 'POST', path: `/api/diary/${day}/generate`, body, note, ...note !== '待ちの数も' && !/x|2026-\d-/.test(day) && { mask: ['queue_depth'] } });
const makeWeek = (start) => ({ method: 'POST', path: `/api/weekly/${start}/generate` });
// DB が断った文には、C++ 版だけ部品の名前が付く
const done = { ...allJobsDone, rewrite: (json) => allJobsDone.rewrite(json).replace(/lapilli::sqlite: step: (.*?) \(code \d+\)/g, '$1') };
const read = (...days) => days.map((day) => ({ method: 'PATCH', path: `/api/diary/${day}`, body: {}, note: '大きな列も返る' }));
const readWeek = (...starts) => starts.map((start) => ({ path: `/api/weekly/${start}` }));

const hours = (day) => Array.from({ length: 24 }, (_, hour) => `${day}T${String(hour).padStart(2, '0')}:00`);
function forecast(day, { code = 61, rain = {} } = {}) {
  const time = [...hours('2026-03-06'), ...hours(day)];
  return {
    hourly: { time, temperature: [], precipitation: time.map((at) => (at.startsWith(day) ? rain[Number(at.slice(11, 13))] ?? 0 : 9)), precipitation_probability: [], weather_code: time.map((_, i) => (i === 24 + 20 ? 80 : i === 24 + 22 ? 53 : 3)) },
    daily: { time: ['2026-03-06', day], weather_code: [0, code], temperature_max: [1, 12.5], temperature_min: [1, -0.4], precipitation_sum: [0, 3.25], sunrise: [], sunset: [] },
  };
}
function seedWeather(db) {
  const add = db.prepare("INSERT INTO weather_snapshots (fetched_at, date, lat, lon, current_json, hourly_json, daily_json) VALUES (?, ?, 35, 139, NULL, ?, ?)");
  const save = (at, day, { hourly, daily }) => add.run(at, day, hourly && JSON.stringify(hourly), daily && JSON.stringify(daily));
  save(2, FIRST, forecast(FIRST, { rain: { 9: 0.5, 10: 2, 11: 0.4, 23: 1 } }));
  save(1, FIRST, forecast(FIRST, { code: 0 }));
  save(1, SPRING, { ...forecast(SPRING, { code: 71 }), hourly: null });
  save(1, LAST, forecast('2026-03-10'));
}

function seedMaterials(db) {
  seedDays(db, 500);
  seedProfile(db);
  seedWeather(db);
  const plugin = db.prepare('INSERT INTO plugin_diary_entries (plugin_id, date, summary, data_json, created_at) VALUES (?, ?, ?, ?, ?)');
  plugin.run('later', FIRST, '二つ目', '{"n":1}', '2026-03-08');
  plugin.run('app', FIRST, '体重を測った', null, '2026-03-07');
  db.prepare("INSERT INTO diary_entries (date, notes, status) VALUES (?, 'この日のメモ\n2 行目', 'done')").run(FIRST);
  // 同じページを続けて開いたものと、開くたびの記録が無い日
  const visit = db.prepare("INSERT INTO visit_events (url, domain, visited_at) VALUES (?, 'r.test', ?)");
  ['03:00:00', '03:01:59', '03:03:58', '03:06:00'].forEach((time) => visit.run('https://r.test/', `${LAST} ${time}`));
  db.prepare("INSERT INTO page_visits (url, title, last_seen_at) VALUES ('https://only-touched.test/', 'x', '2026-01-11 03:00:00')").run();
  const report = db.prepare("INSERT INTO diary_entries (date, summary, work_content, work_minutes, status) VALUES (?, ?, ?, ?, 'done')");
  report.run('2026-03-02', '長い日記 '.repeat(300), 'x', 61);
  report.run('2026-03-03', '', '作業だけ', 60);
  report.run('2026-03-04', null, null, null);
}
const seedRepos = (...names) => (db) => {
  const add = db.prepare("INSERT INTO repo_watch (provider, owner, name, html_url, sort_order) VALUES ('github', 'o', ?, 'x', ?)");
  names.forEach((name, order) => add.run(name, order));
};

const commit = (sha, message, extra = {}) => ({ sha, html_url: `https://github.test/${sha}`, commit: { message, author: { name: '人', date: '2026-03-07T01:00:00Z' } }, ...extra });
const COMMITS = {
  '/repos/o/one/commits': [commit('0123456789', '直し\n\n本文'), commit('b', 'x'.repeat(250)), commit('c', 'c'), commit('d', 'd')],
  '/repos/o/two/commits': Array.from({ length: 5 }, (_, i) => commit(`t${i}`, `二つ目 ${i}`)),
  '/repos/o/empty/commits': [],
};
const FOUND = { items: [commit('s1', '探したもの', { repository: { full_name: 'other/repo' } }), commit('s2', 'リポが無い', { commit: { message: 'm', committer: { date: '2026-03-07T02:00:00Z' } }, author: { login: 'login' } })] };

async function fakeGithub(search = { status: 200, body: JSON.stringify(FOUND) }) {
  const received = [];
  const server = createServer((req, res) => {
    const url = new URL(req.url, 'http://github.test');
    const isSearch = url.pathname === '/search/commits';
    if (isSearch ? url.searchParams.get('q').startsWith('org:') : !url.searchParams.has('author')) { res.writeHead(404); res.end('{}'); return; } // 開発量の取得 (D5) は、ここでは見ない
    received.push(`${req.url} ${req.headers.authorization}`);
    const answer = isSearch ? search : COMMITS[url.pathname] ? { status: 200, body: JSON.stringify(COMMITS[url.pathname]) } : { status: 404, body: '{}' };
    res.writeHead(answer.status);
    res.end(answer.body);
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return {
    env: { MEMORIA_GITHUB_API_BASE: `http://127.0.0.1:${server.address().port}`, NODE_OPTIONS: `--import ${shim}`, MEMORIA_GH_USER: 'me & you', MEMORIA_GH_TOKEN: 'dummy-token' },
    check: () => [...new Set(received)].filter((key) => received.filter((other) => other === key).length % 2 !== 0).map((key) => `片方にだけ届いた: ${key}`),
    stop: () => new Promise((resolve) => { server.close(resolve); server.closeAllConnections(); }),
  };
}

export const namedFiles = ['diary'];
const memo = { 'diary.global_memo': ' いつものメモ \n' };
export const notices = true;
// 依頼文の全部を、そのまま返事にする
export const setup = async () => ({
  ...await fakeGithub(),
  seed: (db) => { seedMaterials(db); seedRepos('one', 'missing', 'two', 'empty')(db); saveSettings(db, { ...ECHO_CLAUDE, ...memo }); },
  requests: [
    { ...make(FIRST, { improve: ' もっと短く\n ' }, '待ちの数も'), intended: (json) => ({ ...json, queue_depth: json.queue_depth / 4 }) }, done, ...read(FIRST), make(SPRING), make(LAST, { improve: 5 }), make(QUIET, '{broken'), make('2026-01-11', []), done, ...read(SPRING, LAST, QUIET, '2026-01-11'),
    make('2026-3-7'), make('2026-02-30', {}), done, ...read('2026-02-30'),
    makeWeek(FIRST), makeWeek('2026-03-09'), makeWeek('2026-13-01'), makeWeek('x'), done, ...readWeek('2026-03-02', '2026-03-09', '2026-03-07'), makeWeek('2026-03-02'), done, ...readWeek('2026-03-02'),
    { path: `/api/diary?month=2026-03` }, { path: '/api/weekly?month=2026-03' }, { path: `/api/diary/${FIRST}` },
  ],
});

const REPLIES = [
  '本文\n\nWORK_MINUTES: 360', '  本文  \n work minutes ：\t45 \t\n\n', '本文\nWORK_MINUTES: 1441', '本文\nWORK_MINUTES: 1440\n後ろの文', 'WORK_MINUTES: 1\n間\r\nWORK_MINUTES: 2\r\n', 'WORK_MINUTES: 0', '本文だけ ', '本文 WORK_MINUTES: 5', 'WORK_MINUTES: 123456',
  'WORK-MINUTES: 5', 'WORK_MINUTES: 5 分', 'WORK_MINUTES:\u20285', 'x\u2028WORK_MINUTES: 7', 'WORK_MINUTES 9', '\u3000\n', '', 'work_Minutes:00012', '1\n2\n3',
];
const scripted = (api, scene = 'scripted') => ({ 'llm.gamma.base_url': `${api.base}/${scene}/v1`, ...Object.fromEntries(['diary_work', 'diary_highlights', 'diary_weekly'].map((task) => [`llm.${task}.provider`, 'gamma'])) });
const setupScripted = (settings, requests, seed = seedMaterials) => async () => {
  const api = await startFakeApi();
  return { seed: (db) => { seed(db); saveSettings(db, settings(api)); }, requests, check: api.unpaired, stop: async () => api.close() };
};
const pendingDay = (back) => new Date(Date.now() - back * 86_400_000 + 9 * 3_600_000).toISOString().slice(0, 10);

export const variants = [
  { name: 'replies', setup: setupScripted((api) => scripted(api), REPLIES.flatMap((reply, i) => [make(FIRST, { improve: replyMark(reply) }, `返事 ${i}`), done, ...read(FIRST)])) },
  { name: 'llm-fails', setup: setupScripted((api) => scripted(api, 'fails'), [make(FIRST), make(QUIET), done, makeWeek(FIRST), done, ...read(FIRST, QUIET), ...readWeek('2026-03-02')]) },
  { name: 'highlights-fail', setup: setupScripted((api) => ({ ...ECHO_CLAUDE, 'llm.gamma.base_url': `${api.base}/fails/v1`, 'llm.diary_highlights.provider': 'gamma' }), [make(FIRST), done, ...read(FIRST)]) },
  { name: 'no-llm', seed: (db) => { seedMaterials(db); saveSettings(db, Object.fromEntries(['diary_work', 'diary_highlights', 'diary_weekly'].map((task) => [`llm.${task}.provider`, 'algorithm']))); }, requests: [make(FIRST), done, makeWeek(FIRST), done, ...read(FIRST), ...readWeek('2026-03-02')] },
  { name: 'nothing', seed: (db) => { addInputColumn(db); saveSettings(db, ECHO_CLAUDE); }, requests: [make(FIRST), done, makeWeek(FIRST), done, ...read(FIRST), ...readWeek('2026-03-02')] },
  {
    name: 'github-search',
    setup: async () => ({ ...await fakeGithub(), seed: (db) => { addInputColumn(db); saveSettings(db, ECHO_CLAUDE); }, requests: [make(FIRST), done, makeWeek(FIRST), done, ...read(FIRST), ...readWeek('2026-03-02')] }),
  },
  {
    name: 'github-refuses',
    setup: async () => ({ ...await fakeGithub({ status: 422, body: `${'だめ'.repeat(200)}` }), seed: (db) => { addInputColumn(db); saveSettings(db, ECHO_CLAUDE); }, requests: [make(FIRST), done, ...read(FIRST)] }),
  },
  {
    name: 'resume',
    seed: (db) => {
      addInputColumn(db);
      saveSettings(db, NO_CLAUDE);
      const entry = db.prepare('INSERT INTO diary_entries (date, status, summary) VALUES (?, ?, ?)');
      [[1, 'pending'], [3, 'done'], [5, 'pending'], [13, 'pending'], [16, 'pending'], [2, 'error']].forEach(([back, status]) => entry.run(pendingDay(back), status, `前の要約 ${back}`));
    },
    requests: [done, { path: '/api/diary' }, ...read(...[1, 2, 3, 5, 13, 16].map(pendingDay))],
  },
  { name: 'new-york', env: { TZ: 'America/New_York' }, seed: (db) => { seedMaterials(db); saveSettings(db, ECHO_CLAUDE); }, requests: [make(FIRST), make(SPRING), done, makeWeek(FIRST), done, ...read(FIRST, SPRING), ...readWeek('2026-03-02')] },
];
