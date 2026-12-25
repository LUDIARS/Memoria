// ブックマーク: 保存・一覧・編集・HTML・書き出しと取り込み (外のページの取得は fetch-page.mjs)
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { notSummarized, refused, settledBookmark } from '../lib/compare.mjs';

const TOKEN = 'parity-bookmark-token';
export const env = { MEMORIA_BOOKMARK_TOKEN: TOKEN };
export const files = ['html'];

// 検索用の番号は行が変わるたびに付け直されるので、失敗を書かない C++ 版では進み方が違う
export const fixRow = (table, row) => (table === 'clever_search_sources' ? { ...row, id: 0 } : table === 'bookmarks' ? waiting(row) : row);
const waiting = (row) => ({ ...settledBookmark(row), ...row.status === 'pending' && { status: 'done' } });
// 拡張が PUT も送るので、C++ 版は使えるやり方に足す
const withPut = (headers) => ({ ...headers, 'access-control-allow-methods': 'GET,POST,PUT,PATCH,DELETE,OPTIONS' });

const LONG = '長い題名😀'.repeat(120);

export function seed(db, dir) {
  mkdirSync(join(dir, 'html'), { recursive: true });
  writeFileSync(join(dir, 'html', 'seed-1.html'), '<!doctype html><title>種</title><p>本文 😀</p>');
  writeFileSync(join(dir, 'html', 'seed-2.html'), Buffer.from([0xef, 0xbb, 0xbf, 0x3c, 0x70, 0x3e, 0xff, 0xfe, 0x41]));
  db.exec(`
    INSERT INTO app_settings (key, value) VALUES ('features.bookmarks.auto_summarize', '0'), ('llm.bin.claude', '/nonexistent/claude');
    INSERT INTO bookmarks (id, url, title, html_path, summary, memo, status, created_at, updated_at, last_accessed_at, access_count) VALUES
      (1, 'https://a.test/1', 'B の題名', 'seed-1.html', '要約 abc', 'メモ', 'done', '2025-01-01 00:00:00', '2025-01-01 00:00:00', '2025-03-01 00:00:00', 3),
      (2, 'https://a.test/2', 'a small title', 'seed-2.html', NULL, '', 'error', '2025-01-02 00:00:00', '2025-01-02 00:00:00', NULL, 0),
      (3, 'https://b.test/ABC', '日本語の題名', 'gone.html', 'x_y%z', '', 'done', '2025-01-03 00:00:00', '2025-01-03 00:00:00', '2025-01-04 00:00:00', 1),
      (4, 'https://b.test/4', '本文なし', '', NULL, '', 'done', '2025-01-04 00:00:00', '2025-01-04 00:00:00', NULL, 0);
    INSERT INTO bookmark_categories (bookmark_id, category) VALUES (1, 'web'), (1, 'あ'), (3, 'web'), (3, 'Zeta');
    INSERT INTO accesses (bookmark_id, accessed_at) VALUES (1, '2025-01-01 00:00:00'), (1, '2025-03-01 00:00:00'), (3, '2025-01-04 00:00:00');
    INSERT INTO word_clouds (origin, origin_bookmark_id, label, status, result_json) VALUES
      ('bookmark', 1, '古い', 'done', '{"words":[]}'), ('bookmark', 1, '新しい', 'done', '{"words":[{"w":"語","n":1.5}]}'),
      ('bookmark', 1, '途中', 'pending', NULL), ('bookmark', 3, '壊れた', 'done', '{oops');
    INSERT INTO page_metadata (url, title, meta_description, og_type, status, error) VALUES ('https://ext.test/known', '前の題名', '前の説明', 'website', 'error', '前の失敗');
  `);
}

const LOOPBACK = { host: 'localhost' };
// extension/popup.js と background.js が送る形
const EXTENSION = {
  'content-type': 'application/json', origin: 'chrome-extension://abcdefghijklmnopabcdefghijklmnop', 'sec-fetch-site': 'none', 'sec-fetch-mode': 'cors',
};
const save = (body, headers = LOOPBACK) => ({ method: 'POST', path: '/api/bookmark', body, headers, intended: notSummarized });
const patch = (id, body) => ({ method: 'PATCH', path: `/api/bookmarks/${id}`, body });

const page = (head, body = '') => `<html lang="ja"><head>${head}</head><body>${body}</body></html>`;
const cardPage = page(`
  <meta charset="utf-8"><title>  題名の
   タグ &amp; more </title>
  <meta property="og:title" content=" カードの題名 &quot;引用&quot; &hearts; ">
  <meta name="description" content="後ろの説明"><meta property='og:description' content='説明の  1
  行目 &#x1F600; &copy 2025'>
  <meta property="og:image" content="/img/カード.png?a=b c"><meta property="og:type" content="article">
  <script>var x = '<meta property="og:title" content="偽物">';</script>`, '<p>本文<b>太字</p><noscript><img src="x"></noscript>');

export const requests = [
  { path: '/api/bookmarks' },
  ...['created_asc', 'accessed_desc', 'accessed_asc', 'title_asc', 'unknown'].map((sort) => ({ path: `/api/bookmarks?sort=${sort}` })),
  { path: '/api/bookmarks?category=web' },
  { path: '/api/bookmarks?category=web&q=ABC&limit=1' },
  { path: `/api/bookmarks?q=${encodeURIComponent(' 題名 ')}` },
  { path: '/api/bookmarks?q=%25&category=', note: '% は、C++ 版ではただの文字', intended: (json) => { const items = json.items.filter(({ summary }) => summary?.includes('%')); return { ...json, items, total: items.length }; } },
  { path: '/api/bookmarks?limit=2&offset=1' },
  { path: '/api/bookmarks?limit=2.7&offset=1.2' },
  { path: '/api/bookmarks?limit=0&offset=-5' },
  { path: '/api/bookmarks?limit=-3' },
  { path: '/api/bookmarks?limit=1e9&offset=abc' },
  { path: '/api/bookmarks?offset=Infinity' },
  { path: '/api/bookmarks/1' },
  { path: '/api/bookmarks/2' },
  { path: '/api/bookmarks/3', note: '壊れたワードクラウド' },
  { path: '/api/bookmarks/1.0' },
  { path: '/api/bookmarks/99' },
  { path: '/api/bookmarks/x' },
  { path: '/api/bookmarks/1/accesses' },
  { path: '/api/bookmarks/99/accesses' },
  { path: '/api/bookmarks/1/html' },
  { method: 'HEAD', path: '/api/bookmarks/1/html' },
  { path: '/api/bookmarks/2/html', note: 'BOM と壊れた UTF-8 もそのまま返す' },
  { path: '/api/bookmarks/3/html', note: 'ファイルが無い' },
  { path: '/api/bookmarks/99/html' },

  save({ html: cardPage, url: 'https://ext.test/article?x=1#frag', title: '拡張から' }),
  save({ html: cardPage, url: 'https://ext.test/article?x=1#frag', title: '2 度目' }),
  save({ html: page('<title>&lt;b&gt;だけ</title>'), url: 'https://ext.test/known' }),
  save({ html: '', url: 'https://ext.test/empty', title: '' }),
  save({ html: page('<meta name="twitter:title" content="T"><meta name="twitter:image:src" content="https://日本語.test/a.png">'), url: 'https://ext.test/twitter', title: LONG }),
  save({ html: page(`<title>${LONG}</title><meta name=description content='${'説明 '.repeat(300)}'>`), url: 'https://ext.test/long', title: 5 }),
  save({ html: cardPage, url: 'ただの文字', title: 'URL でない' }),
  save({ html: '<p>\ud800 片割れ</p>', url: 'https://ext.test/surrogate', title: 'x' }),
  save({ html: 1, url: 'https://ext.test/bad' }),
  save({ html: 'x' }),
  save('null'),
  save('{'),
  save('[1]'),
  save(JSON.stringify({ html: 'x', url: 'https://ext.test/plain' }), { ...LOOPBACK, 'content-type': 'text/plain' }),
  save(JSON.stringify({ html: 'x', url: 'https://ext.test/charset', title: 'c' }), { ...LOOPBACK, 'content-type': 'Application/JSON ; charset=utf-8' }),
  save({ html: 'x', url: 'https://ext.test/no-token' }, { ...LOOPBACK, ...EXTENSION }),
  save({ html: 'x', url: 'https://ext.test/bad-token' }, { ...LOOPBACK, ...EXTENSION, 'x-memoria-bookmark-token': 'wrong' }),
  save({ html: page('<title>拡張</title>'), url: 'https://ext.test/token', title: '拡張' }, { ...LOOPBACK, ...EXTENSION, 'x-memoria-bookmark-token': TOKEN }),
  refused(save({ html: page('<title>中継</title>'), url: 'https://ext.test/proxy', title: '中継' }, { ...EXTENSION, host: 'memoria.example', 'x-memoria-bookmark-token': TOKEN })),
  refused(save({ html: 'x', url: 'https://ext.test/site' }, { ...LOOPBACK, 'content-type': 'application/json', origin: 'https://evil.example', 'x-memoria-bookmark-token': TOKEN })),
  refused(save({ html: 'x', url: 'https://ext.test/null-origin' }, { ...LOOPBACK, 'content-type': 'application/json', origin: 'null', 'x-memoria-bookmark-token': TOKEN })),
  { method: 'OPTIONS', path: '/api/bookmark', headers: { ...LOOPBACK, ...EXTENSION, 'access-control-request-method': 'POST', 'access-control-request-headers': 'content-type,x-memoria-bookmark-token' }, note: '拡張の preflight', intendedHeaders: withPut },
  save({ html: 'あ'.repeat(1_300_000), url: 'https://ext.test/big', title: '4 MiB に近いページ' }),
  save('{"html":"', { ...LOOPBACK, 'content-type': 'application/json', 'content-length': String(4 * 1024 * 1024 + 1) }),
  { path: '/api/bookmarks?q=ext.test&limit=200&sort=title_asc', intended: (json) => ({ ...json, items: json.items.map(waiting) }) },
  { path: '/api/bookmarks/5', intended: waiting },
  { path: '/api/bookmarks/5/html' },

  patch(1, { memo: '  直した ', categories: ['  新 ', 'web', '', 3, null, 'web', ['a', 'b']] }),
  patch(1, { memo: 5, categories: 'x' }),
  patch(1, { categories: [] }),
  patch(3, { memo: '' }),
  patch(3, '{'),
  patch(99, { memo: 'x' }),
  { method: 'DELETE', path: '/api/bookmarks/3' },
  { method: 'DELETE', path: '/api/bookmarks/3' },
  { method: 'DELETE', path: '/api/bookmarks/2' },
  { method: 'DELETE', path: '/api/bookmarks/4', note: 'HTML の無い行' },
  { method: 'DELETE', path: '/api/bookmarks/x' },
  { method: 'POST', path: '/api/bookmarks/99/resummarize', headers: LOOPBACK },

  { method: 'POST', path: '/api/export', body: { ids: [...Array(20).keys()] } },
  { method: 'POST', path: '/api/export', body: { ids: [5, '1', 99, 'x', null, 5], includeHtml: false } },
  { method: 'POST', path: '/api/export', body: { ids: [1], includeHtml: 0 } },
  { method: 'POST', path: '/api/import', body: { bookmarks: [
    { url: 'https://imp.test/1', title: '取り込み', summary: '要約', memo: 'メモ', categories: ['x', ' y ', 'x', 7], html: '<p>取り込み</p>', created_at: '2020-01-01', access_count: 9 },
    { url: 'https://imp.test/2', title: 5, summary: 5, memo: null, categories: 'x', html: '' },
    { url: 'https://imp.test/1', title: '重なり' }, { url: '' }, { url: 5 }, null, 'x', { title: 'URL なし' }, { url: 'https://a.test/1' },
  ] } },
  { method: 'POST', path: '/api/import', body: { bookmarks: 'x' } },
  { method: 'POST', path: '/api/import', body: '{' },
  { method: 'POST', path: '/api/import', body: '[]' },
  { path: '/api/bookmarks?q=imp.test&sort=title_asc' },

  { path: '/share' },
  { path: '/share?url=ftp%3A%2F%2Fa.test' },
  { path: '/share?text=http%3A%2F%2F' },
  { path: '/api/error-log' },
];

// 全部の書き出しは作った時刻の順なので、時刻の決まった行だけで比べる
export const variants = [{
  name: 'export-all',
  seed,
  requests: [
    { method: 'POST', path: '/api/export' },
    { method: 'POST', path: '/api/export', body: { includeHtml: 'no' } },
    { method: 'POST', path: '/api/export', body: '{' },
    { method: 'POST', path: '/api/export', body: '[]', headers: { host: 'attacker.example' }, note: 'この端末の名前でない' },
    { method: 'POST', path: '/api/import', body: '{}', headers: { origin: 'https://evil.example' }, note: 'ほかのサイトから' },
    { path: '/share?url=http%3A%2F%2F127.0.0.1%2F', headers: { origin: 'https://evil.example' }, note: 'ほかのサイトから' },
  ],
}];
