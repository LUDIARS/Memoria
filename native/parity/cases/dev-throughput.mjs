// 開発量: 偽の Revisor と偽の GitHub から集めた、日ごとの行・コミットの控え・画面への応答。両方に届いた要求も比べる
import { once } from 'node:events';
import { createServer } from 'node:http';

const shim = new URL('../fixtures/search-gap-shim.mjs', import.meta.url).href;
const DAY_MS = 86_400_000;
const START = Date.now();
/** 今日 (日本時間) から index 日前の日付 */
const dayOf = (index) => new Date(START + 9 * 3_600_000 - index * DAY_MS).toISOString().slice(0, 10);
const shaOf = (n) => n.toString(16).padStart(40, '0');
const hit = (n, repo = 'o/r') => ({ sha: shaOf(n), repository: { full_name: repo } });
const answer = (body, status = 200, headers = {}) => ({ status, headers, body: typeof body === 'string' ? body : JSON.stringify(body) });
const count = (total, more) => answer({ total_count: total, incomplete_results: false, ...more });
const hits = (total, items, more) => count(total, { items, ...more });
const many = (from, length) => Array.from({ length }, (_, index) => hit(from + index, 'o/cached'));

// [コミットの数の答え, コミットの一覧の答え (ページごと)]。書いていない日は、始めの行に両方ある
const DAYS = {
  0: [count(5), [hits(4, [hit(1), hit(2, 'o.x/r_2-a'), hit(1), hit(3), hit(3, 'o/other')])]],
  1: [count(0), [hits(0, [])]],
  2: [answer('{"message":"x"}', 500), [hits(1, [hit(1)])]], 3: [count(9, { incomplete_results: true }), [answer('x', 404)]],
  4: [answer({ total_count: '7' }), [hits(150, many(1000, 100)), hits(150, many(1100, 50))]], 5: [count(12), [hits(150, many(1000, 100)), hits(151, many(1100, 51))]],
  6: [answer('null'), [hits(1001, [])]], 7: [count(3, { incomplete_results: 'x' }), [hits(1, [hit(4)], { incomplete_results: true })]], 8: [count(1.5), [hits(2, [hit(1)])]],
  9: [count(1), [hits(1, [{ sha: 'x', repository: { full_name: 'o/r' } }])]], 10: [count(1), [hits(1, [{ sha: shaOf(1) }])]], 11: [count(1), [hits(1, [hit(1, 'o/r/x')])]], 12: [count(1), [hits(1, [null])]],
  13: [count(1), [hits(1, [hit(20)])]], 14: [count(1), [hits(1, [hit(21)])]], 15: [count(1), [hits(1, [hit(22)])]], 16: [count(1), [hits(1, [hit(23)])]], 17: [count(1), [hits(1, [hit(24)])]], 18: [count(1), [hits(1, [hit(25)])]],
  19: [count(1), [hits(1, [hit(26)])]], 20: [count(1), [hits(-1, [])]], 21: [count(1), [answer({ total_count: 1 })]], 22: [count(1), [hits(1, [{ sha: shaOf(1), repository: { full_name: 'あ/r' } }])]], 23: [count(1), [hits(1000, many(0, 100)), hits(1000, many(0, 100))]],
};
const file = (filename, additions) => ({ filename, additions });
const files = (...list) => answer({ files: list });
const next = (body) => ({ ...body, headers: { link: '<https://x>; rel="prev", <https://y>; rel="next"' } });
const full = Array.from({ length: 100 }, (_, index) => file(`f${index}.ts`, 1));
const COMMITS = {
  [shaOf(1)]: () => files(file('a.ts', 10), file('README.md', 100), file('src/x.CPP', 3), file('dist/a.js', 50), file('a\\vendor\\b.c', 7), file('Dist/a.js', 5), file('x.min.js', 9), file('A.Designer.cs', 9), file('build', 1), file('.next/a.ts', 1), file('a/reports/b.ts', 1), file('src/report.ts', 2), file('c.h', 0)),
  [shaOf(2)]: (page) => (page === '1' ? next(files(file('a.py', 1))) : files(file('b.py', 2))), [shaOf(3)]: () => files(),
  [shaOf(20)]: () => answer({}), [shaOf(21)]: () => files(file('a.ts', -1)), [shaOf(22)]: () => files(file(5, 1)), [shaOf(23)]: () => files(file('a.ts', 1.5)), [shaOf(24)]: () => answer('', 404),
  [shaOf(25)]: () => next(answer({ files: full })), [shaOf(26)]: (page) => (Number(page) < 30 ? next(files(file('a.ts', 1))) : next(files(file('b.ts', 1)))),
};
const pull = (repository, updatedAt, status = 'merged') => ({ id: 1, repository, status, updatedAt });
const PULLS = [
  pull('LUDIARS/A', new Date(START).toISOString()), pull('LUDIARS/B', new Date(START).toISOString()), pull('LUDIARS/A', new Date(START).toISOString()), pull('LUDIARS/A', new Date(START).toISOString(), 'open'),
  pull('LUDIARS/A', `${dayOf(3)}T00:00:00+09:00`), pull('LUDIARS/A', `${dayOf(3)}T14:59:59.999Z`), pull('LUDIARS/A', `${dayOf(3)}T15:00:00Z`), pull('LUDIARS/日本', `${dayOf(29)}T01:00:00Z`), pull('LUDIARS/A', '2020-01-01T00:00:00Z'),
  pull('LUDIARS/A', 'x'), pull(5, new Date(START).toISOString()), pull('LUDIARS/A', 5), null, 'x', [], {},
];
const SEEN = ['authorization', 'accept', 'x-github-api-version', 'user-agent'];

/** scene は { days, commits, revisor } の上書き */
export async function setupWith({ days = DAYS, revisor = answer({ pullRequests: PULLS }), revisorUrl, env = {} } = {}, more = []) {
  const received = [];
  const server = createServer((req, res) => {
    const url = new URL(req.url, 'http://fake.test');
    const isRevisor = url.pathname.startsWith('/v1/');
    received.push(JSON.stringify([req.method, req.url, isRevisor ? '' : SEEN.map((name) => req.headers[name])]));
    const page = url.searchParams.get('page');
    const reply = () => {
      if (isRevisor) return revisor;
      if (url.pathname !== '/search/commits') return COMMITS[url.pathname.split('/').at(-1)]?.(page) ?? answer({ message: 'Not Found' }, 404);
      const day = Object.keys(days).find((index) => url.searchParams.get('q').includes(`:${dayOf(index)}T00:00:00+09:00..`));
      return page === null ? days[day]?.[0] : days[day]?.[1][page - 1];
    };
    const { status, headers, body } = reply() ?? answer('{}', 418);
    res.writeHead(status, headers);
    res.end(body);
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  const base = `http://127.0.0.1:${server.address().port}`;
  return {
    seed, requests: [finished, ...more],
    env: { REVISOR_URL: revisorUrl ?? `${base}/somewhere?x=1`, MEMORIA_GITHUB_API_BASE: base, MEMORIA_GITHUB_SEARCH_GAP_MS: '5', NODE_OPTIONS: `--import ${shim}`, ...env },
    check: () => [...new Set(received)].filter((key) => received.filter((other) => other === key).length % 2 !== 0).map((key) => `片方にだけ届いた: ${key}`),
    stop: () => new Promise((resolve) => { server.close(resolve); server.closeAllConnections(); }),
  };
}

function seed(db) {
  const row = db.prepare('INSERT INTO dev_throughput_daily (day, rv_merged, rv_by_repo, commits, code_additions, collected_at) VALUES (?, ?, ?, ?, ?, ?)');
  for (let index = 24; index < 100; index += 1) row.run(dayOf(index), index, ['{"b":1,"a":2,"x":"5","y":null}', '{壊れた', '5', 'null'][index % 4], index, index * 10, '2026-01-01T00:00:00.000Z');
  row.run(dayOf(6), 1, '{}', 4, null, '2026-01-01T00:00:00.000Z');
  const cached = db.prepare('INSERT INTO dev_throughput_code_cache_v1 (repo, sha, additions) VALUES (?, ?, ?)');
  for (const { sha, repository } of many(1000, 200)) cached.run(repository.full_name, sha, 3);
}

// JSON が読めなかった理由と、Node 版の fetch の失敗の文は違う
const maskReason = (body) => body.replace(/(Revisor|GitHub(?: code)? [\d-]+): (?:Unexpected|fetch failed|JSON|127\.0\.0\.1|[Ii]nvalid JSON|cannot|.*?JSON at)[^/"]*/g, '$1: <reason>');
export const finished = { path: '/api/dev-throughput', note: '集め終わるまで待つ', patience: 60_000, rewrite: maskReason, until: ({ sync }) => !sync.running && sync.lastFinishedAt };
const show = (query) => ({ path: `/api/dev-throughput${query}`, rewrite: maskReason });
const sync = { method: 'POST', path: '/api/dev-throughput/sync', rewrite: maskReason };

export const setup = () => setupWith({ env: { FAKE_GH_TOKEN: 'gh-token' } }, [
  ...['?days=1', '?days=0', '?days=-3', '?days=90', '?days=1000', '?days=5.9', '?days=%20%2B7x', '?days=x', '?days=', '?days=1e3'].map(show),
  { ...show(''), headers: { host: 'evil.example' } }, { ...sync, headers: { origin: 'https://evil.example' } }, { method: 'POST', path: '/api/dev-throughput' }, sync, finished,
]);

const limited = answer('{}', 403);
const short = { ...DAYS, 3: [answer('{}', 429), []] };
const VARIANTS = {
  'commits-limited': { days: { ...DAYS, 0: [limited, []] }, env: { GITHUB_TOKEN: 'env-token' }, revisor: answer(PULLS) },
  'commits-limited-later': { days: short, env: { MEMORIA_GH_TOKEN: 'own-token', GITHUB_TOKEN: 'x' }, revisor: answer({ pullRequests: 'x' }) },
  'code-limited': { days: { ...DAYS, 1: [count(1), [limited]] }, env: { MEMORIA_GH_TOKEN: '', DEV_THROUGHPUT_GITHUB_ORG: 'other & org' }, revisor: answer('x', 503) },
  'no-revisor': { days: { ...DAYS, 1: [count(1), [limited]] }, revisorUrl: '' }, 'odd-revisor': { days: { ...DAYS, 1: [count(1), [limited]] }, revisorUrl: 'ftp://x/' }, 'empty-revisor': { days: { ...DAYS, 1: [count(1), [limited]] }, revisor: answer('null') },
};
export const variants = Object.entries(VARIANTS).map(([name, scene]) => ({ name, setup: () => setupWith(scene) }));
