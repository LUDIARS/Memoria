// ドメインの辞書: 一覧・手直し・分類のやり直し。分類の返事は、偽のページに書いた印で決める。
// 分類は https の先頭のページしか見ないので、偽の相手はページごとに番地 (ポート) を分ける
import { replyMark, startFakeApi } from '../lib/fake-llm-api.mjs';
import { OUTSIDE_ADDRESS, startOutside, startOutsideTls } from '../lib/outside.mjs';
import { refused } from '../lib/compare.mjs';

const html = (body, headers = {}, status = 200) => (req, res) => { res.writeHead(status, { 'content-type': 'text/html', ...headers }); res.end(body); };
const page = (head, reply) => `<html><head>${head}</head><body>${replyMark(reply)} 本文  の\n続き</body></html>`;
const GOOD = { site_name: ' サイト ', description: '説明', can_do: '- 読む\n- 書く', kind: 'ブログ' };
const PAGES = {
  good: html(page('<title> 題名 | サイト </title><meta name="description" content=" 説明 の ">', GOOD)),
  blanks: html(page('<title>  前半 – 後半: 続き</title><meta property="og:description" content="OG の説明">', { site_name: '', kind: null })),
  bare: html(replyMark({})),
  separator: html(page('<title>- 頭が区切り</title>', {})),
  long: html(page(`<title>${'題'.repeat(300)}</title>`, { site_name: '名'.repeat(200), description: '説'.repeat(500), can_do: 'で'.repeat(700), kind: '種'.repeat(50) })),
  notJson: html(page('<title>読めない返事</title><meta name="description" content="途中までの説明">', 'わかりません')),
  json: html('{}', { 'content-type': 'application/json' }),
  gone: html('x', {}, 404), forbidden: html('x', {}, 403), broken: html('x', {}, 500),
};
const EDITED = ['good', 'notJson']; // 手で直した行は、分類し直しても直した所が残る

const sql = (value) => `'${value.replaceAll("'", "''")}'`;

function seedWith(api, domains) {
  return (db) => db.exec(`
    INSERT INTO app_settings (key, value) VALUES ('llm.domain_classify.provider', 'gamma'), ('llm.gamma.base_url', '${api.base}/scripted/v1');
    INSERT INTO domain_catalog (domain, title, site_name, description, can_do, kind, notes, user_edited, status, fetched_at) VALUES
      ('a.test', 'A', 'サイト A', '日本語の説明', '- 読む', 'ブログ', 'メモ', 1, 'done', '2025-01-01 00:00:00'),
      ('b.test:8080', 'B', NULL, NULL, NULL, NULL, NULL, 0, 'error', NULL), ('c%d_e.test', NULL, 'x_y', '100%', NULL, NULL, NULL, 0, 'pending', NULL)
      ${EDITED.map((name) => domains[name]).filter(Boolean).map((domain) => `, (${sql(domain)}, '前の題名', '手の名前', '手の説明', NULL, NULL, NULL, 1, 'done', '2025-01-01 00:00:00')`).join('')};
    INSERT INTO page_visits (url, title, first_seen_at, last_seen_at, visit_count) VALUES
      ('https://A.test/1', '', '2025-01-01 00:00:00', datetime('now'), 3), ('https://a.test/2?x=/y', '', '2025-01-01 00:00:00', datetime('now', '-3 days'), 4), ('https://a.test', '', '2025-01-01 00:00:00', '2025-01-01 00:00:00', 5),
      ('http://b.test:8080/', '', '2025-01-01 00:00:00', '2025-01-01 00:00:00', 6), ('http://localhost:3000/', '', '2025-01-01 00:00:00', '2025-01-01 00:00:00', 1), ('a.test/noscheme', '', '2025-01-01 00:00:00', '2025-01-01 00:00:00', 7),
      ('https://new.invalid/a', '', '2025-01-01 00:00:00', '2025-01-01 00:00:00', 1);
    INSERT INTO visit_events (url, domain, visited_at) VALUES ('https://new.invalid/a', 'new.invalid', '2025-01-01 00:00:00'), ('https://new.invalid/b', 'new.invalid', '2025-01-01 00:00:00'),
      ('https://日本語.invalid/', NULL, '2025-01-01 00:00:00'), ('not a url', NULL, '2025-01-01 00:00:00'), ('', NULL, '2025-01-01 00:00:00');
  `);
}

const patch = (domain, body, note) => ({ method: 'PATCH', path: `/api/domains/${domain}`, body, note });
const fromUrl = (url) => ({ method: 'POST', path: '/api/domains/from-url', body: { url } });
const recatalog = (body, note) => ({ method: 'POST', path: '/api/domains/recatalog-all', body, mask: ['queue_depth'], note });
const finished = { path: '/api/queue/items', note: '全部終わるまで待つ', until: (body) => body.domain.depth === 0, rewrite: (text) => text.replace(/"(enqueuedAt|startedAt|finishedAt)":\d+/g, '"$1":0') };

const requestsFor = (domains) => [
  { path: '/api/domains' }, { path: '/api/domains?q=' }, { path: '/api/domains?q=%20%E8%AA%AC%E6%98%8E%20' }, { path: '/api/domains?q=x_y' }, { path: '/api/domains?q=%25' }, { path: '/api/domains?q=no-such' },
  { path: '/api/domains/a.test' }, { path: '/api/domains/A.TEST' }, { path: '/api/domains/c%25d_e.test' }, { path: '/api/domains/none.test' }, { path: '/api/domains/b.test:8080' },
  patch('a.test', { site_name: '新しい名前', notes: null, kind: 5, domain_private: true, unknown: 'x' }), patch('a.test', {}, '何も変えない'), patch('a.test', { domain_private: 0 }), patch('a.test', { domain_private: 2, title: 'x' }),
  patch('B.test:8080', { description: '', domain_private: 1 }), patch('a.test', '{', '読めない本文'), patch('a.test', '[]'), patch('none.test', { notes: 'x' }),
  { method: 'DELETE', path: '/api/domains/c%25d_e.test' }, { method: 'DELETE', path: '/api/domains/none.test' },
  { method: 'POST', path: '/api/domains/localhost/regenerate' }, { method: 'POST', path: '/api/domains/127.0.0.1/regenerate' }, refused({ method: 'POST', path: '/api/domains/a.test/regenerate', headers: { host: 'memoria.example' } }),
  ...['', '   ', 'x', 'localhost', '.com', 'a.b', 'a.b1c', 'http://localhost:1/', 'HTTPS://127.0.0.1/', 'http://', 'https://a b/', 'ftp://a.test/', 5, null, ['x.invalid']].map(fromUrl),
  ...['Bare.invalid/path', 'sub.bare.invalid:81?x=1', 'HTTP://User@Upper.INVALID:80/x', 'https://日本語.invalid/', 'a.test', '1.2.co日本'].map(fromUrl),
  { method: 'POST', path: '/api/domains/from-url', body: 'null' }, { method: 'POST', path: '/api/domains/from-url', body: '{' },
  finished,
  recatalog(undefined), recatalog({ force: 'true' }, 'true 以外は無視'), finished,
  recatalog({ force: true }), finished,
  ...Object.values(domains).map((domain) => ({ method: 'POST', path: `/api/domains/${domain}/regenerate` })), finished,
  { path: '/api/domains' },
];

/** 失敗の理由の文は、通信と JSON の部品が違うので比べない。 */
const fixRow = (_table, row) => Object.fromEntries(Object.entries(row).map(([key, value]) => [key,
  key === 'error' && value ? value.replace(/^fetch: .*/s, 'fetch: <理由>').replace(/(json parse: )(?!Unexpected end).*/s, '$1<理由>') : value]));
const maskErrors = (item) => (item.path.startsWith('/api/domains') ? { ...item, rewrite: (text) => text.replace(/"error":"(fetch: |claude: json parse: )(?!Unexpected end)(?:\\.|[^"\\])*"/g, '"error":"$1<理由>"') } : item);

export async function setup() {
  const api = await startFakeApi();
  const hasAddress = await startOutside(() => ({})).then((server) => server && server.stop().then(() => true));
  if (!hasAddress) console.log(`note domains: ${OUTSIDE_ADDRESS} がこの端末に無いので、分類の結果は比べていない (lib/outside.mjs)`);
  const sites = hasAddress ? await startOutsideTls(PAGES.good, PAGES) : null;
  const domains = sites ? Object.fromEntries(Object.keys(PAGES).map((name) => [name, new URL(sites.url(name)).host])) : {};
  return {
    env: sites?.env, seed: seedWith(api, domains), fixRow, requests: requestsFor(domains).map(maskErrors),
    check: api.unpaired,
    stop: async () => { api.close(); await sites?.stop(); },
  };
}
