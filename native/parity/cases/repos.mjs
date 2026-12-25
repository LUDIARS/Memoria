// 作業一覧に出すリポ。偽の GitHub に届いた要求も比べる
import { once } from 'node:events';
import { createServer } from 'node:http';

import { makeRandom } from '../lib/samples.mjs';

const shim = new URL('../fixtures/github-shim.mjs', import.meta.url).href;
const SEEN_HEADERS = ['authorization', 'accept', 'x-github-api-version', 'user-agent'];
const at = (minute) => `2026-03-05T00:${String(minute).padStart(2, '0')}:00Z`;

const commits = (count) => Array.from({ length: count }, (_, i) => ({
  sha: `sha${i}`, html_url: i % 3 ? `https://github.test/c/${i}` : undefined, author: i % 2 ? { login: `人${i}` } : null,
  commit: { message: `件名 ${i}\n\n本文`, author: { name: '名前', date: at(i) }, committer: i % 4 ? { date: at(i + 1) } : undefined },
}));
const random = makeRandom(3);
const listed = (kind, count, from) => Array.from({ length: count }, (_, i) => ({
  number: from + i, title: `${kind} ${i}`, html_url: `https://github.test/${kind}/${i}`, state: i % 5 ? 'open' : undefined, updated_at: i % 7 ? at(random.int(20)) : undefined, user: i % 4 ? { login: 'me' } : null,
}));
const run = { status: 'completed', conclusion: null, html_url: 'https://github.test/run', name: 'CI', updated_at: at(9) };
const REPOS = {
  full: { repo: { default_branch: 'feat/日本 語', open_issues_count: 99 }, commits: commits(12), pulls: listed('pull', 50, 1), issues: [...listed('issue', 30, 100), { number: 1, title: 'PR', html_url: 'x', pull_request: {} }], 'actions/runs': { workflow_runs: [run, {}] } },
  odd: {
    repo: { default_branch: 'main' }, commits: [{ sha: 'abc', commit: { message: '' } }, { sha: '', html_url: 'x' }, { commit: {} }, { sha: 'd', html_url: '' }],
    pulls: [{ number: '1', title: 't', html_url: 'u' }, { number: 2, title: '', html_url: 'u' }, { number: 3, title: 't' }, { number: 4, title: 't', html_url: 'u' }], issues: [{ number: 4, title: '同じ番号', html_url: 'u' }, { number: 5, title: 5, html_url: 'u' }], 'actions/runs': { workflow_runs: [] },
  },
  empty: { repo: {}, commits: [], pulls: [], issues: [] },
  lists: { repo: { default_branch: 'main', open_issues_count: '3' }, commits: {}, pulls: {}, issues: {}, 'actions/runs': {} },
  'only-repo': { repo: { default_branch: 'main', open_issues_count: 7 } },
  'no-issues': { repo: { default_branch: null, open_issues_count: 2 }, pulls: listed('pull', 3, 1) },
};
const NOT_FOUND = `{"message":"Not Found${'。'.repeat(300)}"}`;

async function startGithub() {
  const received = [];
  const server = createServer((req, res) => {
    const url = new URL(req.url, 'http://github.test');
    const [, , , name, ...rest] = url.pathname.split('/');
    // 開発量の取得 (D5) は、ここでは見ない
    if (req.headers['user-agent'] === 'Memoria-repo-watch') received.push(JSON.stringify([req.method, req.url, SEEN_HEADERS.map((header) => req.headers[header])]));
    if (name === 'moved') { res.writeHead(301, { location: `/repos/o/${['full', ...rest].join('/')}${url.search}` }); res.end(); return; }
    if (name === 'not-json') { res.writeHead(200); res.end('<html>'); return; }
    const answer = REPOS[name]?.[rest.join('/') || 'repo'];
    res.writeHead(answer ? 200 : 404, { 'content-type': 'application/json' });
    res.end(answer ? JSON.stringify(answer) : NOT_FOUND);
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return {
    base: `http://127.0.0.1:${server.address().port}`,
    check: () => [...new Set(received)].filter((key) => received.filter((other) => other === key).length % 2 !== 0).map((key) => `片方にだけ届いた: ${key}`),
    stop: () => new Promise((resolve) => { server.close(resolve); server.closeAllConnections(); }),
  };
}

// JSON の部品が違うので、読めなかった理由の文は比べない
const REASON = '(Unexpected token|invalid json|data\\.map is not|GitHub: the list of)';
const maskReason = (text) => text.replace(new RegExp(`${REASON}(?:\\\\.|[^"\\\\])*`, 'g'), '<一覧でない>');
const fixRow = (_table, row) => (row.fetch_error ? { ...row, fetch_error: row.fetch_error.replace(new RegExp(`${REASON}.*`), '<一覧でない>') } : row);

const withGithub = (requests, env = {}) => async () => {
  const github = await startGithub();
  return { requests: requests.map((item) => ({ rewrite: maskReason, ...item })), fixRow, env: { ...env, MEMORIA_GITHUB_API_BASE: github.base, NODE_OPTIONS: `--import ${shim}` }, check: github.check, stop: github.stop };
};
const add = (url, note) => ({ method: 'POST', path: '/api/repos', body: { url }, note });
const read = (path) => ({ path: `/api/repos${path}` });
const refresh = (path) => ({ method: 'POST', path: `/api/repos/${path}` });

export function seed(db) {
  db.exec("INSERT INTO diary_settings (key, value) VALUES ('github_token', 'dummy-token')");
  const insert = db.prepare('INSERT INTO repo_watch (id, provider, owner, name, html_url, sort_order, default_branch) VALUES (?, ?, ?, ?, ?, ?, ?)');
  insert.run(5, 'gitlab', 'o', 'elsewhere', 'https://gitlab.test/o/elsewhere', 4, 'main');
  insert.run(6, 'github', 'o', 'full', 'https://github.com/o/full', 1, null);
  const item = db.prepare("INSERT INTO repo_watch_items (repo_id, kind, number, title, html_url, state, author, updated_at) VALUES (?, 'pr', ?, '前のもの', 'u', 'open', null, ?)");
  for (let i = 0; i < 9; i++) item.run(5 + (i % 2), i, i % 3 ? at(i) : null);
}
const names = Object.keys(REPOS).filter((name) => name !== 'full');
export const setup = withGithub([
  read(''), ...['5', '6', '7', 'x', '1e0', 'Infinity', '5.5'].map((id) => read(`/${id}/items`)), ...['?limit=2', '?limit=0', '?limit=99'].map((query) => read(`/5/items${query}`)), ...['?limit=-3', '?limit=2.5', '?limit=x'].map((query) => read(`/6/items${query}`)),
  read('/6/commits'), read('/5/commits'), read('/7/commits'), read('/x/commits'), refresh('6/refresh'), refresh('5/refresh'), refresh('7/refresh'), refresh('x/refresh'),
  ...['', '?limit=3', '?limit=0', '?limit=-3', '?limit=99', '?limit=2.5', '?limit=x'].map((query) => read(`/6/commits${query}`)), read('/6/items'), read('/6/items?limit=7'),
  add('o/full', 'もうある'), ...names.map((name) => add(`o/${name}`)), add('o/missing', '見つからない'), add('o/not-json'), add('https://github.com/o/moved/tree/main?x#y', '名前の変わったリポ'),
  ...[7, 8, 9, 10, 11, 12, 13, 14].map((id) => read(`/${id}/commits`)),
  // 書き方の揺れ。どれも偽の相手には無いリポなので、名前の読み取りだけを見る
  ...[' https://www.GitHub.com/Owner/Name.git ', 'github.com/a/b', 'HTTP://github.com/a/b.c/d', 'git@github.com:x/y.git', 'GIT@GitHub.com:x/y/z.GIT', 'git@github.com:x/.git', 'n/m.git', 'n/m.GIT', 'n/m.git.git', 'n/_x', '_n/x', '日本/語', 'github.com/日本/語', 'github.com/a?b/c d',
    'https://gitlab.com/a/b', 'a/b/c', 'a', '/', '', '   ', 'git@github.com:x', 'git@github.com:x/y\nz', 'github.com//x', 'github.com/x/', 'ftp://github.com/a/b'].map((url) => add(url)),
  ...[5, null, ['a/b']].map((url) => add(url)), { method: 'POST', path: '/api/repos', body: 'null' }, { method: 'POST', path: '/api/repos', body: '壊れた' },
  read(''),
  ...['5', '5', 'x', '1.5', '99'].map((id) => ({ method: 'DELETE', path: `/api/repos/${id}` })), ...Array.from({ length: 20 }, (_, i) => ({ method: 'DELETE', path: `/api/repos/${15 + i}` })),
  refresh('refresh'), read(''),
]);
export const variants = [
  { name: 'env-token', seed: () => {}, setup: withGithub([read(''), add('o/empty'), refresh('refresh')], { MEMORIA_GH_TOKEN: 'env-token' }) },
  { name: 'no-token', seed: () => {}, setup: withGithub([read(''), refresh('refresh'), add('o/full')]) },
];
