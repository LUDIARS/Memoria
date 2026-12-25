// MCP サーバとフック (mcp-server/・server/hooks/ と memoria-mcp) を、同じ偽の Memoria を相手に動かし、答えと、本体へ届いた要求を比べる。
//   node native/parity/mcp.mjs --native <memoria-mcp> [--mcp <mcp-server ディレクトリ>] [--server <server ディレクトリ>]
import assert from 'node:assert/strict';
import { execFileSync, spawn } from 'node:child_process';
import { once } from 'node:events';
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { text } from 'node:stream/consumers';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual, parseArgs } from 'node:util';

import { maskNow } from './lib/compare.mjs';

const here = dirname(fileURLToPath(import.meta.url));
const { values: args } = parseArgs({ options: { native: { type: 'string' }, mcp: { type: 'string' }, server: { type: 'string' } } });
assert(args.native, '--native <memoria-mcp> が要ります');
const native = resolve(args.native);
const mcpDir = resolve(args.mcp ?? join(here, '..', '..', 'mcp-server'));
const hooksDir = join(resolve(args.server ?? join(here, '..', '..', 'server')), 'hooks');

const BOOKMARKS = [
  { id: 1, url: 'https://a.test/?q=ＡＢ', title: 'ＡＢＣ の題名', summary: null, memo: 'Memo', categories: ['技術', 'x'], last_accessed_at: null, access_count: 0, created_at: '2026-01-02 03:04:05', html_path: '出さない' },
  { id: 2, url: 'https://b.test/', title: null, summary: 'まとめ ÀB', memo: null, categories: [], last_accessed_at: '2026-01-02', created_at: 'x' }, { id: 3 }, ...Array.from({ length: 60 }, (_, index) => ({ id: 10 + index, title: `たくさん ${index}` })),
];
const PAGES = {
  '/api/bookmarks': { items: BOOKMARKS }, '/api/bookmarks/1': BOOKMARKS[0], '/api/bookmarks/2': BOOKMARKS[1], '/api/bookmarks/3': BOOKMARKS[2], '/api/bookmarks/1/html': `<p>${'本文'.repeat(20_000)}</p>`, '/api/bookmarks/3/html': '<p>短い</p>', '/api/bookmarks/a%20b': { id: 'a b', title: 5 },
  '/api/categories': { items: [{ category: '技術', count: 2 }] }, '/api/visits/suggested': { items: [] }, '/api/tasks': { items: [{ id: 1, nested: { list: [1, [], {}], 'あ': null } }] },
  'POST /api/visits/bookmark': { results: [{ url: 'x', status: 'saved', id: 5 }] }, 'POST /api/tasks': { task: { id: 1, title: 'x' } }, 'POST /api/external-chat/messages': { ok: true, id: 1 }, 'POST /api/implementation-notes': { note: null, id: 7 }, 'POST /api/activity/event': { ok: true },
};
/** 検索は、Node 版が一覧を読んでから自分で探し、C++ 版は本体に頼む (q と limit)。本体の代わりに、同じ探し方で答える */
function searched(query) {
  const wanted = query.get('q').toLowerCase();
  const found = BOOKMARKS.filter((one) => ['title', 'url', 'summary', 'memo'].some((key) => (one[key] ?? '').toLowerCase().includes(wanted)));
  return { items: found.slice(0, Number(query.get('limit'))) };
}
const withoutSearch = (url) => (url.startsWith('/api/bookmarks?q=') ? url.replace(/q=[^&]*&limit=\d+&?/, '') : url);
const received = [];
const memoria = createServer(async (req, res) => {
  const body = await text(req);
  const { pathname: path, searchParams: query } = new URL(req.url, 'http://fake.test');
  // 空の検索の "?" を残すかは Node の版で変わる
  received.push(JSON.stringify([req.method, withoutSearch(req.url).replace(/\?$/, ''), req.method === 'POST' ? req.headers['content-type'].split(';')[0] : '', body]));
  const page = path === '/api/bookmarks' && query.has('q') ? searched(query) : PAGES[req.method === 'GET' ? path : `${req.method} ${path}`];
  if (page === undefined) { res.writeHead(404, { 'content-type': 'application/json' }); res.end(`{"error":"${'無い'.repeat(150)}"}`); return; }
  res.writeHead(200, { 'content-type': typeof page === 'string' ? 'text/html; charset=utf-8' : 'application/json' });
  res.end(typeof page === 'string' ? page : JSON.stringify(page));
});
memoria.keepAliveTimeout = 60_000; // 使い回しの途中で切ると、Node 版は同じ要求を送り直すことがある
memoria.listen(0, '127.0.0.1');
await once(memoria, 'listening');
const base = `http://127.0.0.1:${memoria.address().port}`;

const initialize = (protocolVersion) => ({ method: 'initialize', params: { protocolVersion, capabilities: { x: {} }, clientInfo: { name: 't', version: '1' } } });
const tool = (name, input) => ({ method: 'tools/call', params: { name, arguments: input } });
const wrong = [undefined, null, 5, '', 'x', true, [], {}, 0, -1, 1.5, 1e9];
const each = (name, key, good) => wrong.map((value) => tool(name, { ...good, [key]: value }));
const CALLS = [
  ...['2025-06-18', '2024-10-07', '2025-11-25', '1999-01-01', '日本'].map(initialize), ...['ping', 'tools/list', 'resources/list', 'resources/templates/list', 'prompts/list', 'logging/setLevel', 'completion/complete', 'foo', ''].map((method) => ({ method })),
  { method: 'ping', params: { _meta: { progressToken: 1 } } }, { method: 'tools/list', params: {} },
  ...['review-todays-unsaved', 'summarise-recent', 'x', ''].map((name) => ({ method: 'prompts/get', params: { name } })),
  ...['memoria://bookmark/1', 'memoria://bookmark/2', 'memoria://bookmark/3', 'memoria://bookmark/404', 'memoria://bookmark/a%20b', 'memoria://bookmark/', 'memoria://bookmark/1/2', 'memoria://bookmark/1,2', 'MEMORIA://bookmark/1', 'memoria://other/1', 'https://a.test/'].map((uri) => ({ method: 'resources/read', params: { uri } })),
  tool('nothing', {}), tool('nothing'), tool('list_categories', {}), tool('list_categories', { x: 1 }), tool('list_categories'), tool('search_bookmarks'),
  ...['ａｂｃ', 'àb', 'memo', 'たくさん', 'A.TEST', ' ', '無い'].map((query) => tool('search_bookmarks', { query })), tool('search_bookmarks', { query: 'た', limit: 3, category: '技 術&x' }), tool('search_bookmarks', { query: 'た', limit: 100, category: '' }),
  ...each('search_bookmarks', 'query', {}), ...each('search_bookmarks', 'limit', { query: 'x' }), ...each('search_bookmarks', 'category', { query: 'x' }), tool('search_bookmarks', { limit: 101, category: 5 }), tool('search_bookmarks', { query: 'x', limit: -1.5 }),
  ...[{ id: 1 }, { id: 1, include_html: true }, { id: 2, include_html: true }, { id: 3, include_html: true }, { id: 404 }, { id: 1, include_html: false }].map((input) => tool('get_bookmark', input)), ...each('get_bookmark', 'id', {}).slice(0, 11), ...each('get_bookmark', 'include_html', { id: 1 }),
  tool('save_url', { url: 'https://a.test/日本?x' }), tool('save_url', { url: 'mailto:x' }), ...each('save_url', 'url', {}),
  tool('get_unsaved_visits', {}), tool('get_unsaved_visits', { days: 365 }), tool('get_unsaved_visits', { days: 366 }), ...each('get_unsaved_visits', 'days', {}), tool('recent_bookmarks', {}), tool('recent_bookmarks', { limit: 2 }), tool('recent_bookmarks', { limit: 50 }), tool('recent_bookmarks', { limit: 51 }),
  tool('add_task', { title: '買い物', details: '', due_at: '2026-01-02', share_actio: true, extra: 1 }), tool('add_task', { title: 'x', due_at: '' }), ...each('add_task', 'title', {}), ...each('add_task', 'share_actio', { title: 'x' }), tool('add_task', {}),
  tool('list_tasks', {}), tool('list_tasks', { status: 'doing', limit: 5 }), ...each('list_tasks', 'status', {}), tool('list_tasks', { status: 'x', limit: 0 }),
  tool('record_chat_message', { source: 's', content: 'こんにちは 😀', role: 'user', conversation_id: 'c', metadata: { a: [1, null], b: { c: 'x' } } }), tool('record_chat_message', { source: 's', content: 'x' }), ...each('record_chat_message', 'metadata', { source: 's', content: 'x' }), tool('record_chat_message', {}),
  tool('add_implementation_note', { product: 'p', title: 't', good_points: 'g', bad_points: '', shareable: true }), tool('add_implementation_note', { product: 'p', title: 't' }), tool('add_implementation_note', { product: '', shareable: 'x' }),
];
const LINES = [
  ...CALLS.map((call, index) => JSON.stringify({ jsonrpc: '2.0', id: index % 7 === 0 ? `s${index}` : index, ...call })), '', '読めない文', '[]', 'null', '{"jsonrpc":"2.0","method":"notifications/initialized"}', '{"jsonrpc":"2.0","method":"notifications/unknown"}',
  '{"jsonrpc":"2.0","id":"last","method":"ping"}\r',
];

const env = { PATH: process.env.PATH, HOME: process.env.HOME, TZ: 'Asia/Tokyo', MEMORIA_URL: base };
const nodeCommands = { mcp: [join(mcpDir, 'index.js')], 'claude-code': [join(hooksDir, 'claude-code-prompt.mjs')], codex: [join(hooksDir, 'codex-prompt.mjs')], 'post-commit': [join(hooksDir, 'post-commit.mjs')] };
const commandOf = (side, name) => (side === 'node' ? [process.execPath, nodeCommands[name]] : [native, name === 'mcp' ? [] : ['hook', name]]);

/** 標準入力に input を渡して動かす。answers があれば、その数の行が返るまで入力を閉じない */
async function run(side, name, input, { cwd = tmpdir(), more = {}, answers = 0 } = {}) {
  received.length = 0;
  const [command, start] = commandOf(side, name);
  const child = spawn(command, start, { cwd, stdio: ['pipe', 'pipe', 'pipe'], env: { ...env, ...more } });
  child.stdout.setEncoding('utf8');
  let out = '';
  const errors = text(child.stderr);
  child.stdin.on('error', () => {}); // 読み切らずに終わることもある
  const closed = once(child, 'close');
  child.stdin.write(input);
  await new Promise((done) => {
    const check = () => { if (out.split('\n').length > answers) done(); };
    child.stdout.on('data', (chunk) => { out += chunk; check(); });
    child.once('close', done);
    check();
  });
  child.stdin.end();
  await closed; // 終わったあとに届く出力も読み切る
  return { code: child.exitCode, out: out.split('\n').sort(), errors: await errors, requests: received.map((one) => maskNow(one).replace(/:\d{13}\\"/g, ':<ms>\\"')).sort() };
}

let failures = 0;
function report(title, expected, actual) {
  if (isDeepStrictEqual(expected, actual)) return true;
  failures += 1;
  console.log(`FAIL ${title}`);
  for (const [side, value, other] of [['Node', expected, actual], ['C++', actual, expected]]) {
    const rest = (key, part) => { const left = [...other[key]]; return part.filter((one) => { const at = left.indexOf(one); if (at >= 0) left.splice(at, 1); return at < 0; }); };
    const own = Object.fromEntries(Object.entries(value).map(([key, part]) => [key, Array.isArray(part) ? rest(key, part) : part]));
    console.log(`--- ${side}\n${JSON.stringify(own, null, 1).slice(0, Number(process.env.PARITY_SHOWN ?? 4000))}`);
  }
  return false;
}

async function compare(title, name, input, options) {
  const [expected, actual] = [await run('node', name, input, options), await run('cpp', name, input, options)];
  if (report(title, expected, actual)) console.log(`ok   ${title}: 答え ${actual.out.length - 1} 行、要求 ${actual.requests.length} 個`);
}

const work = mkdtempSync(join(tmpdir(), 'memoria-mcp-'));
try {
  await compare('MCP', 'mcp', `${LINES.join('\n')}\n`, { answers: CALLS.length + 1, more: { MEMORIA_URL: `${base}//` } });

  const prompts = ['', '{', 'null', '[]', '5', '{}', JSON.stringify({ prompt: '依頼 😀'.repeat(100), session_id: 'abc', cwd: '/w/日本 語' }), JSON.stringify({ prompt: 5, session_id: 7, cwd: '' }), JSON.stringify({ user_prompt: 'x', sid: 's' })];
  for (const name of ['claude-code', 'codex']) for (const [index, input] of prompts.entries()) await compare(`フック ${name} ${index}`, name, input);
  await compare('フック 本体が無い', 'claude-code', '{}', { more: { MEMORIA_URL: 'http://127.0.0.1:9' } });

  const git = (...line) => execFileSync('git', line, { cwd: work, stdio: 'ignore', env: { ...env, GIT_AUTHOR_NAME: '人', GIT_AUTHOR_EMAIL: 'a@x.test', GIT_COMMITTER_NAME: '人', GIT_COMMITTER_EMAIL: 'a@x.test', GIT_AUTHOR_DATE: '2026-01-02T03:04:05+09:00', GIT_COMMITTER_DATE: '2026-01-02T03:04:05+09:00' } });
  await compare('commit のフック: リポの外', 'post-commit', '', { cwd: work });
  git('init', '-b', '枝');
  await compare('commit のフック: commit が無い', 'post-commit', '', { cwd: work });
  writeFileSync(join(work, '日本 語.txt'), 'x');
  git('add', '-A');
  git('commit', '-m', '始め');
  await compare('commit のフック: 1 行の説明', 'post-commit', '', { cwd: work });
  for (let index = 0; index < 205; index += 1) writeFileSync(join(work, `f${index}`), 'x');
  git('remote', 'add', 'origin', 'https://github.test/o/r.git');
  git('add', '-A');
  git('commit', '-m', `直し\n\n${'本文\n'.repeat(1500)}`);
  await compare('commit のフック: 長い説明とたくさんのファイル', 'post-commit', '', { cwd: work });
} finally {
  rmSync(work, { recursive: true, force: true });
  memoria.close();
  memoria.closeAllConnections();
}
process.exitCode = failures === 0 ? 0 : 1;
