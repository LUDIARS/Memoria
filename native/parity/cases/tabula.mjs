// Tabula への取り次ぎ: 編集画面の中継・文書の一覧・会話と Notion と Markdown の取り込み・保存したページの読み直し。偽の Tabula に届く要求も比べる
import { mkdirSync, writeFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { once } from 'node:events';
import { join } from 'node:path';
import { text } from 'node:stream/consumers';
import { refused } from '../lib/compare.mjs';

const HOST = { host: 'localhost:9000' };
const get = (path, headers = {}) => ({ path, headers: { ...HOST, ...headers } });
const post = (path, body, headers = {}) => ({ method: 'POST', path, body, headers: { ...HOST, ...headers } });
// 部品の違いで変わる、失敗の理由の文
const failing = (item) => ({ ...item, rewrite: (body) => body.replace(/^\{"error":"(?:[^"\\]|\\.)*"/, '{"error":"<理由>"') });

async function startTabula() {
  const calls = [];
  const server = createServer(async (req, res) => {
    const body = await text(req);
    const headers = Object.fromEntries(['origin', 'authorization', 'content-type', 'if-match', 'cookie', 'x-secret'].map((name) => [name, req.headers[name]]));
    calls.push(JSON.stringify([req.method, req.url, headers, body]));
    const reply = (status, value, type = 'application/json', more = {}) => res.writeHead(status, { ...(type && { 'content-type': type }), ...more }).end(value);
    const path = new URL(req.url, 'http://x').pathname.replace(/^\/base/, '');
    if (/\/imports$/.test(path)) {
      const { note } = JSON.parse(body).bundle;
      if (note.title === '断る') return reply(503, 'x');
      return reply(200, JSON.stringify({ url: 'x', note: { id: `n-${note.source_ref}`, title: note.title }, more: 1 }));
    }
    if (path === '/api/session') return reply(200, '{"mode":"x","user":"利用者","loginAvailable":true}');
    if (/memoria\/pages\/gone$/.test(path)) return reply(404, '{}');
    if (/memoria\/pages\/broken$/.test(path)) return reply(200, '<html>');
    if (/memoria\/pages/.test(path)) return reply(200, JSON.stringify({ path: req.url, items: [1, '日本語'], url: '/tabula/x' }));
    if (path.endsWith('.js')) return reply(200, Buffer.from([0x00, 0xff, 0x41]), 'text/javascript', { etag: '"e"', 'set-cookie': 'a=b', 'x-secret': '1' });
    if (path.endsWith('.css')) return reply(302, '', 'text/css', { location: '/elsewhere' });
    if (path.endsWith('/snapshot')) return reply(200, '<script>1</script>', 'text/html');
    if (path.endsWith('/history')) return reply(500, '{"error":"x"}');
    if (req.method === 'DELETE') return reply(409, '{"error":"古い"}', 'application/json', { etag: 'W/"2"' });
    return reply(200, JSON.stringify({ ok: true }));
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  const unpaired = () => [...Map.groupBy(calls, (call) => call)].filter(([, all]) => all.length % 2 !== 0).map(([call, all]) => `${call.slice(0, 1500)} が ${all.length} 回`);
  return { base: `http://127.0.0.1:${server.address().port}`, unpaired, stop: () => { server.closeAllConnections(); server.close(); } };
}

const send = (method, path, body, headers = {}) => ({ method, path, body, headers: { ...HOST, origin: 'http://localhost:9000', ...headers } });
const RELAY = [
  ...['/tabula', '/tabula/', '/tabula/?a=1&b=%E3%81%82', '/tabula/index.html', '/tabula/app.js', '/tabula/%61pp.js', '/tabula/app.min.js', '/tabula/app.css', '/tabula/app.map', '/tabula/x/app.js', '/tabula/api/session', '/tabula/api/session?workspace=shared&x=%20&workspace=y&z', '/tabula/api/session/', '/tabula/api/login', '/tabula/api/local/imports',
    '/tabula/api/local/pages', '/tabula/api/local/pages/', '/tabula/api/local/pages//', '/tabula/api/local/pagesx', '/tabula/api/local/pages?q=日本'.replace('日本', '%E6%97%A5'), '/tabula/api/local/pages/a_b-1', '/tabula/api/local/pages/a.b', '/tabula/api/local/pages/a/', '/tabula/api/local/pages/a/snapshot', '/tabula/api/local/pages/a/snapshot/1', '/tabula/api/local/pages/a/history', '/tabula/api/local/pages/a/history/12', '/tabula/api/local/pages/a/history/x', '/tabula/api/local/pages/a/comments',
    '/tabula/api/local/pages/a/comments/c-1/', '/tabula/api/local/pages/a/comments/c/d', '/tabula/api/local/pages/a/other', '/tabula/%E3%81%82'].map((path) => get(path)),
  get('/tabula/app.js', { cookie: 'secret', authorization: 'Bearer x', 'if-none-match': '"e"', 'if-match': 'm', 'x-secret': '1' }), refused(get('/tabula/', { 'sec-fetch-site': 'cross-site' })), refused(get('/tabula', { 'sec-fetch-site': 'same-site' })), get('/tabula/', { origin: 'https://evil.test' }),
  send('POST', '/tabula/api/local/pages', { title: '新しい' }), send('PUT', '/tabula/api/local/pages/a', '{"x":1}', { 'if-match': '"1"', 'content-type': 'application/json; charset=utf-8', cookie: 'x' }), send('DELETE', '/tabula/api/local/pages/a', undefined), send('PATCH', '/tabula/api/local/pages/a', '{}'), send('POST', '/tabula/api/session', '{}'), send('POST', '/tabula/', '{}'),
  { ...send('POST', '/tabula/api/local/pages', '{}'), headers: HOST }, { method: 'HEAD', path: '/tabula/', headers: HOST }, { method: 'HEAD', path: '/tabula/api/session', headers: HOST },
];
const READING = [
  get('/api/tabula'), get('/api/tabula', { 'x-forwarded-proto': 'https' }), refused(get('/api/tabula', { 'sec-fetch-site': 'cross-site' })), ...['', '?offset=', '?offset=20&q=%E6%97%A5+x%26', '?offset=1e2', '?offset=-0', '?offset=-1', '?offset=1.5', '?offset=x', '?offset=9007199254740992', `?q=${'a'.repeat(250)}`].map((query) => get(`/api/tabula/pages${query}`)),
  ...['a-b_1', 'a.b', 'x'.repeat(100), 'x'.repeat(101), 'gone', '%E3%81%82', 'a%2Fb'].map((id) => get(`/api/tabula/pages/${id}`)), failing(get('/api/tabula/pages/broken')),
];

const chat = (more) => ({ source: 'claude', url: 'https://claude.ai/chat/1', title: '会話', messages: [{ role: 'user', text: ' 質問 ' }, { role: 'assistant', text: '答え', ts: '2026-01-02' }, { role: 'user', text: ' ' }, { role: 'x', text: 5 }, { text: '話し手なし' }], ...more });
const page = (more) => ({ url: 'https://notion.so/x', title: '長'.repeat(250), blocks: [{ kind: 'heading_1', text: '見出し' }, { kind: 'todo', text: 'する', checked: false }, { kind: 'code', text: 'x', lang: null, indent: 2 }, { kind: 'divider' }, { text: '種類なし' }, [], { kind: 'bookmark', url: 'https://a.test/' }, { kind: 'bookmark', url: 'u', title: '題', caption: '説明', image: 'i' }, { kind: 'bookmark', caption: '説明だけ' }, { kind: 'bookmark' }], ...more });
const note = (more) => ({ external_id: 'e-1', title: '題名', markdown: '# 見出し\n\n本文 "引用"', source: 'my-tool', ...more });
const NOTES = [
  post('/api/notes/from-chat', chat()), post('/api/notes/from-chat', chat({ conversation_id: 'c-1', memo: '覚え書き', title: undefined, url: undefined })), post('/api/notes/from-chat', chat({ also_create_note: false, source: 'gemini', conversation_id: 5, title: null })), post('/api/notes/from-chat', chat({ also_create_note: 0, messages: [], source: 'chatgpt', title: '長'.repeat(210) })),
  post('/api/notes/from-chat', chat({ source: 'other' })), post('/api/notes/from-chat', chat({ messages: {} })), post('/api/notes/from-chat', chat({ messages: Array.from({ length: 20_001 }, () => 0) })), post('/api/notes/from-chat', chat({ messages: [null] })), post('/api/notes/from-chat', 'null'), failing(post('/api/notes/from-chat', '{oops')), failing(post('/api/notes/from-chat')),
  post('/api/notes/from-chat', chat({ title: '断る' })), failing(post('/api/notes/from-chat', chat({ title: 5 }))),
  post('/api/notes/from-notion', page()), post('/api/notes/from-notion', page({ page_id: 'p-1', memo: '覚え書き', also_bookmark: true, title: '短い' })), post('/api/notes/from-notion', page({ also_bookmark: 1, url: 'https://a.test/1', blocks: [] })), post('/api/notes/from-notion', page({ url: 5 })), post('/api/notes/from-notion', page({ title: undefined })), post('/api/notes/from-notion', page({ blocks: 'x' })), post('/api/notes/from-notion', page({ blocks: [null] })), failing(post('/api/notes/from-notion', page({ blocks: [5] }))),
  post('/api/notes/from-text', note()), post('/api/notes/from-text', note({ title: '別の題名' })), post('/api/notes/from-text', note({ external_id: ' ' })), post('/api/notes/from-text', note({ external_id: '😀'.repeat(101) })), post('/api/notes/from-text', note({ external_id: '長'.repeat(200) })), post('/api/notes/from-text', note({ source: 'My' })), post('/api/notes/from-text', note({ source: 'a'.repeat(65) })), post('/api/notes/from-text', note({ title: ' ' })), post('/api/notes/from-text', note({ title: '長'.repeat(201) })),
  post('/api/notes/from-text', note({ markdown: '' })), post('/api/notes/from-text', note({ markdown: 'あ'.repeat(68_267) })), post('/api/notes/from-text', note({ external_id: 'e-2', markdown: '\u0001'.repeat(204_800) })), post('/api/notes/from-text', '{oops'), post('/api/notes/from-text', note({ external_id: 'e-3', title: '断る' })), post('/api/notes/from-text', note({ external_id: 'e-3' })),
  ...['GET', 'POST', 'PUT', 'PATCH', 'DELETE'].map((method) => ({ method, path: '/api/notes/1/blocks', headers: HOST })), get('/api/notes'), get('/api/notes/'), refused(post('/api/notes/from-text', note(), { 'sec-fetch-site': 'cross-site' })), post('/api/notes/from-text', note(), { origin: 'https://evil.test' }), get('/api/notes/x', { 'x-forwarded-proto': 'https' }),
];

const PAGES = [
  ['https://claude.ai/chat/1', '<title>窓</title><div data-testid="user-message">質問</div><div data-testid="message-content">答え</div>'], ['https://x.chatgpt.com/c', '<div data-message-author-role="user" data-message-id="1">質問</div>'], ['https://www.notion.so/Title-0123456789abcdefABCDEF0123456789?x', '<title>N</title><div data-block-id="1" class="notion-text-block">本文</div>'],
  ['https://a.notion.site/x', '<p>ブロックなし</p>'], ['https://a.test/', '<title>x</title><article><h1>記事 [1]</h1><p>本文 *強調* &lt;b&gt;</p><script>x</script></article>'], ['', ''], ['https://a.test/none', null], ['https://claude.ai/empty', '<p>会話なし</p>'],
];
function seed(db, dir) {
  mkdirSync(join(dir, 'html'));
  const add = db.prepare("INSERT INTO bookmarks (id, url, title, html_path, memo, summary, status) VALUES (?, ?, ?, ?, ?, ?, 'done')");
  PAGES.forEach(([url, html], index) => {
    if (html !== null) writeFileSync(join(dir, 'html', `${index + 1}.html`), html);
    add.run(index + 1, url, `題名 ${index + 1}`, index === 5 ? '' : `${index + 1}.html`, index === 4 ? '覚え書き (1)' : '', index === 4 ? '要約 #1' : null);
  });
}
const reparse = (id, body = {}) => post(`/api/bookmarks/${id}/reparse`, body);
const REPARSED = [
  ...[1, 2, 3, 4, 5, 6, 8, 99, 'x', 1.5, 1e300].map((id) => reparse(id)), failing(reparse(7)), reparse(1, { memo: '覚え書き' }), reparse(4, { memo: '覚え書き' }), reparse(5, { kind: 'chat', chat_source: 'gemini' }), reparse(5, { kind: 'chat' }), reparse(5, { kind: 'chat', chat_source: 'other' }), reparse(5, { kind: 'notion' }), reparse(1, { kind: 'notion', memo: 'x' }), reparse(1, { kind: 'other' }), reparse(1, { kind: '' }), reparse(3, { kind: 'chat', chat_source: '' }), failing(reparse(1, '{oops')), reparse(1, 'null'),
  refused({ ...reparse(1), headers: { ...HOST, 'sec-fetch-site': 'cross-site' } }), get('/api/bookmarks?limit=100'),
];

const scenario = (name, requests, env) => ({
  name,
  setup: async () => {
    const tabula = await startTabula();
    return { requests, env: env(tabula.base), check: tabula.unpaired, stop: async () => tabula.stop() };
  },
  seed,
});
const local = (base) => ({ MEMORIA_TABULA_URL: `${base}/base` });
const shared = (base) => ({ MEMORIA_TABULA_MODE: 'shared', TABULA_URL: base, TABULA_PUBLIC_URL: 'https://tabula.test/', TABULA_READ_TOKEN: 'read', TABULA_IMPORT_TOKEN: 'import' });

export const setup = scenario('', RELAY, local).setup;
export { seed };
export const variants = [
  scenario('reading', READING, local), scenario('notes', NOTES, local), scenario('reparse', REPARSED, local), scenario('shared', [...RELAY.slice(0, 5), ...READING, ...NOTES.slice(0, 3), ...REPARSED.slice(0, 3), NOTES.at(-6), NOTES.at(-3)], shared),
  scenario('not-configured', [RELAY[1], RELAY[2], READING[0], READING[3], NOTES[0], NOTES.at(-6), NOTES.at(-6), REPARSED[0], REPARSED[5]], () => ({})), scenario('unreachable', [RELAY[1], failing(READING[3]), failing(NOTES[0])], () => ({ MEMORIA_TABULA_URL: 'http://127.0.0.1:9' })),
  scenario('odd-mode', [RELAY[1], READING[0], NOTES[0]], () => ({ MEMORIA_TABULA_MODE: 'x' })), scenario('no-token', [READING[3], NOTES[0]], (base) => ({ ...shared(base), TABULA_READ_TOKEN: ' ', TABULA_IMPORT_TOKEN: '' })),
];
