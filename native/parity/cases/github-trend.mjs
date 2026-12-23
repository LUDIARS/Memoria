// 日ごとのコミットの数。偽の GitHub に届いた要求も比べる
import { once } from 'node:events';
import { createServer } from 'node:http';

const shim = new URL('../fixtures/github-shim.mjs', import.meta.url).href;
const DAY_MS = 86_400_000;
const at = (daysBack) => new Date(Date.now() - daysBack * DAY_MS).toISOString();
const commit = (daysBack, message, extra = {}) => ({
  sha: `0123456789abcdef${daysBack}`, html_url: 'https://github.test/c', commit: { message, author: { name: '人', date: at(daysBack) }, committer: { date: at(0) } }, ...extra,
});
const PAGES = {
  '/repos/o/one/commits': [commit(0, '直し\n\n本文'), commit(1.4, 'あ'.repeat(300)), commit(1.6, 'c'), commit(3, 'd'), commit(200, '期間の外')],
  '/repos/o/two/commits': [commit(2, 'x'), { sha: null, commit: { committer: { date: at(2.2) } } }, { commit: null }, null],
  '/repos/o/three/commits': [commit(5, 'x'), commit(5, 'y'), commit(6, 'z')],
  '/repos/o/empty/commits': [],
  '/repositories/42/commits': [commit(4, '名前の変わったリポ')],
};
const MOVED = '/repos/o/moved/commits';
const SEEN_HEADERS = ['authorization', 'accept', 'x-github-api-version', 'user-agent'];

async function setupGithub(requests, env = {}) {
  const received = [];
  const server = createServer((req, res) => {
    const url = new URL(req.url, 'http://github.test');
    // 開発量と作業一覧の取得 (B4・D5) は、ここでは見ない
    if (!url.searchParams.has('author')) { res.writeHead(404); res.end('{}'); return; }
    const day = (name) => url.searchParams.get(name).slice(0, 13);
    received.push(JSON.stringify([url.pathname, [...url.searchParams.keys()], url.searchParams.get('author'), url.searchParams.get('per_page'), day('since'), day('until'), SEEN_HEADERS.map((name) => req.headers[name])]));
    if (url.pathname === MOVED) { res.writeHead(301, { location: `/repositories/42/commits${url.search}` }); res.end(); return; }
    if (url.pathname === '/repos/o/private/commits') { res.writeHead(404); res.end('{"message":"Not Found"}'); return; }
    res.writeHead(200, { 'content-type': 'application/json' });
    res.end(url.pathname === '/repos/o/broken/commits' ? '{"not":"a list"}' : JSON.stringify(PAGES[url.pathname] ?? []));
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return {
    requests,
    env: { ...env, MEMORIA_GITHUB_API_BASE: `http://127.0.0.1:${server.address().port}`, NODE_OPTIONS: `--import ${shim}` },
    check: () => [...new Set(received)].filter((key) => received.filter((other) => other === key).length % 2 !== 0).map((key) => `片方にだけ届いた: ${key}`),
    stop: () => new Promise((resolve) => { server.close(resolve); server.closeAllConnections(); }),
  };
}

const watch = (repos) => (db) => {
  const insert = db.prepare('INSERT INTO repo_watch (provider, owner, name, html_url, sort_order) VALUES (?, ?, ?, ?, ?)');
  repos.forEach(([name, order, provider = 'github']) => insert.run(provider, 'o', name, `https://github.test/o/${name}`, order));
};
const user = (db) => db.exec("INSERT INTO app_settings (key, value) VALUES ('diary.github_user', 'me & you'), ('diary.github_token', 'dummy-token')");
// 作業一覧の取得 (B4) が書く列
export const fixRow = (table, row) => {
  if (table === 'repo_watch') { delete row.fetched_at; delete row.fetch_error; }
  return row;
};
const asked = [{ path: '/api/trends/github' }, { path: '/api/trends/github?days=3' }, { path: '/api/trends/github?days=2.5' }, { path: '/api/trends/github?days=-2' }, { path: '/api/trends/github', note: '覚えている' }];
const failed = [{ path: '/api/trends/github', mask: ['error'] }];

export const seed = (db) => { user(db); watch([['two', 2], ['one', 1], ['three', 3], ['empty', 0], ['private', 0], ['moved', 4], ['elsewhere', 0, 'gitlab']])(db); };
export const setup = () => setupGithub(asked);
export const variants = [
  { name: 'utc', seed, setup: () => setupGithub(asked, { TZ: 'UTC' }) },
  { name: 'from-env', seed: watch([['one', 0]]), setup: () => setupGithub(asked.slice(0, 1), { MEMORIA_GH_USER: 'env-user', MEMORIA_GH_TOKEN: 'env-token' }) },
  { name: 'no-token', seed: watch([['one', 0]]), setup: () => setupGithub(asked.slice(0, 1), { MEMORIA_GH_USER: 'env-user' }) },
  { name: 'no-repos', seed: user, setup: () => setupGithub(asked.slice(0, 1)) },
  { name: 'no-user', seed: watch([['one', 0]]), setup: () => setupGithub(asked.slice(0, 1)) },
  { name: 'broken', seed: (db) => { user(db); watch([['broken', 0], ['one', 1]])(db); }, setup: () => setupGithub([...failed, ...failed]) },
];
