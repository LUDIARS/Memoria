// 日記の GitHub の鍵の確かめ方。偽の GitHub は、鍵ごとに決まった返事をする
import { once } from 'node:events';
import { createServer } from 'node:http';

const shim = new URL('../fixtures/github-shim.mjs', import.meta.url).href;
const ok = (body, headers = {}) => ({ status: 200, body: JSON.stringify(body), headers });
const refused = { status: 401, body: '{"message":"Bad credentials"}' };
const LIMIT = ok({ rate: {} });

// 鍵 (どれも違うもの), 名前, 答え { /user, /rate_limit, /users/<名前> }
const CASES = [
  ['ghp_a', 'me & you', { user: ok({ login: 'me' }, { 'x-oauth-scopes': 'repo, read:user' }), rate: LIMIT, profile: ok({}) }],
  ['ghp_b', '', { user: ok({ name: 'login が無い' }), rate: LIMIT }],
  ['ghx_c', 'u', { user: ok({ login: null }), rate: refused, profile: refused }],
  ['ghp_d', 'u', { user: refused, rate: LIMIT, profile: refused }],
  ['github_pat_e', 'u', { user: refused, rate: LIMIT, profile: ok({}) }],
  ['github_pat_f', 'u', { user: refused, rate: refused, profile: ok({}) }],
  ['gho_g', 'u', { user: refused, rate: LIMIT, profile: ok({}) }],
  ['plain h', 'u', { user: refused, rate: LIMIT, profile: ok({}) }],
  ['gh_i', '日本 語/x', { user: { status: 403, body: 'あ'.repeat(400) }, rate: LIMIT, profile: { status: 404, body: '' } }],
  ['ghs_j', '', { user: { status: 500, body: '' }, rate: { status: 503, body: '<html>' } }],
];
const HEADERS = ['authorization', 'accept', 'x-github-api-version', 'user-agent'];

export async function setup() {
  const received = [];
  const answers = new Map(CASES.map(([token, , answer]) => [`Bearer ${token}`, answer]));
  const server = createServer((req, res) => {
    const kind = { '/user': 'user', '/rate_limit': 'rate' }[req.url] ?? (req.url.startsWith('/users/') ? 'profile' : null);
    const answer = answers.get(req.headers.authorization)?.[kind];
    if (!answer) { res.writeHead(404); res.end('{}'); return; } // 開発量の取得 (D5) は、ここでは見ない
    received.push(JSON.stringify([req.url, HEADERS.map((name) => req.headers[name])]));
    res.writeHead(answer.status, answer.headers);
    res.end(answer.body);
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  const base = `http://127.0.0.1:${server.address().port}`;
  return {
    requests: CASES.flatMap(([token, user]) => [
      { method: 'POST', path: '/api/diary/settings', body: { github_token: token, github_user: user } },
      { method: 'POST', path: '/api/diary/test-github', note: token, rewrite: (body) => body.replaceAll('https://api.github.com', base) },
    ]),
    env: { MEMORIA_GITHUB_API_BASE: base, NODE_OPTIONS: `--import ${shim}` },
    check: () => [...new Set(received)].filter((key) => received.filter((other) => other === key).length % 2 !== 0).map((key) => `片方にだけ届いた: ${key}`),
    stop: () => new Promise((resolve) => { server.close(resolve); server.closeAllConnections(); }),
  };
}
