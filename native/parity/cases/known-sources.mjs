// どこからの要求を受けるか (http/same_machine.hpp)。いま使っている呼び方が全部通り、よそからは断ることを確かめる。
// 相手のアドレスの条件 (Tailscale・LAN) は、手元の通信では作れないので単体テスト (same_machine_test.cpp) にある
import { refused } from '../lib/compare.mjs';
import { failsWithReason, fixRow as fixTaskRow } from './tasks.mjs';

const JSON_TYPE = { 'content-type': 'application/json' };
const EXTENSION = { host: 'localhost:5180', origin: 'chrome-extension://abcdefghijklmnopabcdefghijklmnop', 'sec-fetch-site': 'none', 'sec-fetch-mode': 'cors' };
const EXTENSION_READ = { host: 'localhost:5180', 'sec-fetch-site': 'none', 'sec-fetch-mode': 'cors' }; // 拡張機能の GET には Origin が付かない
const PUBLIC = { host: 'memoria.ai-run-do.com', origin: 'https://memoria.ai-run-do.com', 'x-forwarded-proto': 'https', 'sec-fetch-site': 'same-origin', 'sec-fetch-mode': 'cors' };
const TAILNET = { ...PUBLIC, host: 'study-pc.tail1234.ts.net', origin: 'https://study-pc.tail1234.ts.net' }; // tailscale serve を通したスマホ
const OWN_PAGE = { host: 'localhost:5180', origin: 'http://localhost:5180', 'sec-fetch-site': 'same-origin', 'sec-fetch-mode': 'cors' };
const TOOL = { host: 'localhost:5180' }; // MCP・フック・ほかのサービスの本体

const post = (path, body, headers, note) => ({ method: 'POST', path, body: JSON.stringify(body), headers: { ...JSON_TYPE, ...headers }, note });
const get = (path, headers, note) => ({ path, headers, note });

const visit = (name, headers) => post('/api/access', { url: `https://${name}.test/`, title: name }, headers, name);
const event = (headers, note) => post('/api/activity/event', { source: 'manual', kind: 'note', content: note, occurred_at: '2026-01-02T03:04:05.000Z' }, headers, note);
const preflight = (origin, note) => ({ method: 'OPTIONS', path: '/api/access', headers: { host: 'localhost:5180', origin, 'access-control-request-method': 'POST', 'access-control-request-headers': 'content-type' }, note });

// 裏の分類とページ情報の取得は、終わる時期が 2 つの本体で違う。終わってから止めないと、途中の行と済んだ行を比べてしまう
const classified = { ...get('/api/queue/items', TOOL, '裏の仕事が終わるまで待つ'), until: (body) => body.domain.depth === 0 && body.page.depth === 0, rewrite: () => '{}' };

// 「同じ端末だけ」の経路のうち、C++ 版が、ブックマークの鍵を付けた拡張機能にも開けるもの。中身の無い本文なので、通れば 400 か、何も変わらない 200 になる
const TOKEN = 'parity-bookmark-token';
export const env = { MEMORIA_BOOKMARK_TOKEN: TOKEN };
const KEYED = [['PUT', '/api/extension/rules'], ['POST', '/api/implementation-notes'], ['POST', '/plugins/furusato-nozei/api/bookmarks']];

const EVIL = 'https://evil.example';

export const requests = [
  // 使えないと困るもの
  visit('extension', EXTENSION), get('/api/extension/rules', EXTENSION_READ, '拡張機能の決まり'), { ...post('/api/bookmark', { url: 'https://saved.test/', title: '保存', html: '<p>x</p>' }, { host: 'localhost:5180' }, '画面の印を外した取り込み'), mask: ['queueDepth'] },
  // 拡張が PUT も送るので、C++ 版は使えるやり方に足す
  { ...preflight(EXTENSION.origin, '拡張機能の下調べ'), intendedHeaders: (headers) => ({ ...headers, 'access-control-allow-methods': 'GET,POST,PUT,PATCH,DELETE,OPTIONS' }) },
  ...KEYED.flatMap(([method, path]) => [
    { ...post(path, {}, { ...EXTENSION, 'x-memoria-bookmark-token': TOKEN }, '鍵を付けた拡張機能'), method, onlyNative: ({ status }) => [200, 400].includes(status) },
    { ...post(path, {}, { ...EXTENSION, 'x-memoria-bookmark-token': 'wrong' }, '鍵の違う拡張機能'), method, onlyNative: ({ status }) => status === 403 },
  ]),
  get('/api/bookmarks', TOOL, 'MCP'), event(TOOL, 'フック'), post('/api/external-chat/messages', { source: 's', content: 'こんにちは' }, TOOL, 'MCP の会話'), failsWithReason(get('/api/tasks', TOOL, 'ほかのサービス')),
  ...[['公開用の名前', PUBLIC], ['Tailscale の名前', TAILNET], ['この端末の画面', OWN_PAGE]].flatMap(([note, headers]) => [get('/api/bookmarks', headers, note), event(headers, note), get('/api/diary?month=2026-01', headers, note)]),
  get('/api/bookmarks', { host: 'memoria.ai-run-do.com', 'sec-fetch-site': 'cross-site', 'sec-fetch-mode': 'navigate' }, 'よその画面のリンクから開く'),
  get('/api/health', PUBLIC, '同じ端末だけの経路も、公開用の名前では通る'),
  classified,
  // 断るもの
  ...[
    get('/api/bookmarks', { host: 'evil.example' }, '名前の付け替え'), get('/api/bookmarks', { host: 'localhost:5180', origin: EVIL }, 'よそのページ'), get('/api/bookmarks', { host: 'localhost:5180', origin: 'http://localhost:3000' }, '別の番号のページ'),
    get('/api/bookmarks', { host: 'localhost:5180', 'sec-fetch-site': 'cross-site', 'sec-fetch-mode': 'no-cors' }, 'Origin の無い読み込み'), get('/api/bookmarks', { host: 'localhost:5180', origin: 'null' }, 'null'),
    event({ host: 'localhost:5180', origin: EVIL }, 'よそのページからの書き込み'), visit('evil', { host: 'localhost:5180', origin: EVIL, 'content-type': 'text/plain' }), post('/api/tasks', { title: 'x' }, { host: 'localhost:5180', origin: 'null', 'sec-fetch-site': 'cross-site', 'sec-fetch-mode': 'navigate' }, 'よそのフォーム'),
    preflight(EVIL, 'よそのページの下調べ'), get('/api/bookmarks', { ...EXTENSION, host: 'memoria.ai-run-do.com' }, '中継を通った拡張機能'), get('/api/health', { host: 'study-pc.tail1234.ts.net' }, '同じ端末だけの経路は、Tailscale の名前では開かない'),
  ].map(refused),
];

// ドメインの説明の取得は、どちらも届かない (理由の文だけが違う)
export const fixRow = (table, row) => (table === 'domain_catalog' ? { ...row, error: null } : fixTaskRow(table, row));
