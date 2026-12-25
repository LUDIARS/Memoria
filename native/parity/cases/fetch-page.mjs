// 外のページを取りに行くもの: URL からの保存 (/api/bookmarks/from-url) と、スマホの共有 (/share)。
// 相手は偽の Web サーバ (lib/outside.mjs)。アドレスを足していない端末では、断られるものだけを比べる
import { gzipSync } from 'node:zlib';

import { OUTSIDE_ADDRESS, startOutside, startOutsideTls } from '../lib/outside.mjs';
import { notSummarized, refused, settledBookmark } from '../lib/compare.mjs';

export const files = ['html'];

export function seed(db) {
  db.exec(`
    INSERT INTO app_settings (key, value) VALUES ('features.bookmarks.auto_summarize', '0'), ('llm.bin.claude', '/nonexistent/claude');
    INSERT INTO bookmarks (id, url, title, html_path, created_at, updated_at, status) VALUES (1, 'https://known.test/', '前からある', '', '2025-01-01 00:00:00', '2025-01-01 00:00:00', 'done');
    INSERT INTO page_visits (url, title, first_seen_at, last_seen_at) VALUES ('https://known.test/', '前からある', '2025-01-01 00:00:00', '2025-01-01 00:00:00');
  `);
}

// 検索用の番号は行が変わるたびに付け直されるので、要約と次の要求のどちらが先かで変わる
export function fixRow(table, { id, ...row }) {
  return table === 'clever_search_sources' ? row : settledBookmark({ id, ...row });
}

const fromUrl = (url, note) => ({ method: 'POST', path: '/api/bookmarks/from-url', body: { url }, mask: ['queueDepth'], intended: notSummarized, note });
const share = (query, note) => ({ path: `/share?${new URLSearchParams(query)}`, note });
const saved = (url) => ({ path: `/api/bookmarks?q=${encodeURIComponent(url)}`, note: '共有したページが保存された', until: (body) => body.total === 1, mask: ['items'] });

const REFUSED = [
  'http://127.0.0.1:9/', 'http://localhost:9/', 'http://[::1]:9/', 'http://2130706433/', 'http://0x7f.1/', 'http://017700000001/', 'http://127。0。0。1/',
  'http://10.1.2.3/', 'http://172.31.255.255/', 'http://192.168.0.1/', 'http://169.254.169.254/latest/meta-data/', 'http://100.100.100.100/', 'http://0.0.0.0/',
  'http://192.0.0.8/', 'http://198.19.0.1/', 'http://224.0.0.1/', 'http://255.255.255.255/',
  'http://[::ffff:127.0.0.1]/', 'http://[::ffff:0:10.0.0.1]/', 'http://[64:ff9b::7f00:1]/', 'http://[::7f00:1]/', 'http://[2002:7f00:1::1]/', 'http://[2001::1]/',
  'http://[fc00::1]/', 'http://[fe80::1]/', 'http://[fec0::1]/', 'http://[ff02::1]/', 'http://[::]/',
  'http://user:pass@198.51.100.7/', 'http://user@198.51.100.7/', 'HTTP://127.0.0.1/',
  'http://', 'http://a b/', 'http://[::1/', 'http://x:99999/', 'https://1.2.3.4.5/',
];

const withoutOutside = [
  fromUrl(undefined, 'url なし'), fromUrl(''), fromUrl('ftp://a.test/'), fromUrl(5), fromUrl(' https://known.test/ ', 'もう保存してある'),
  { method: 'POST', path: '/api/bookmarks/from-url', body: 'null' }, { method: 'POST', path: '/api/bookmarks/from-url', body: '{' },
  { method: 'POST', path: '/api/bookmarks/from-url', body: 'url=x', headers: { 'content-type': 'application/x-www-form-urlencoded' } },
  { method: 'POST', path: '/api/bookmarks/from-url', body: { url: 'https://known.test/' }, headers: { host: 'memoria.ai-run-do.com' }, note: '鍵が無い' },
  ...REFUSED.map((url) => fromUrl(url)),
  fromUrl('http://no-such-host.invalid/'),
  share({ url: 'https://known.test/' }, 'もう保存してある'),
  share({ url: 'HTTPS://upper.test/' }, '大文字のスキームは保存しない'),
  share({ url: 'http://127.0.0.1/' }, '断る相手'),
  { path: '/api/bookmarks' },
];

const html = (res, body, headers = {}) => { res.writeHead(200, { 'content-type': 'text/html', ...headers }); res.end(body); };
const redirect = (location, status = 302) => (req, res) => { res.writeHead(status, location === undefined ? {} : { location }); res.end('moved'); };
const SHIFT_JIS_TITLE = Buffer.from([0x93, 0xfa, 0x96, 0x7b, 0x8c, 0xea, 0x87, 0x40, 0x81, 0x60]); // 日本語①～
const EUC_TITLE = Buffer.from([0xc6, 0xfc, 0xcb, 0xdc, 0xb8, 0xec]); // 日本語
const wrap = (head, title) => Buffer.concat([Buffer.from(`<html><head>${head}<title>`), title, Buffer.from('</title></head><body>x</body></html>')]);
const LIMIT = 4 * 1024 * 1024;

const pages = (base) => ({
  '/plain': (req, res) => html(res, '<title>\n 題名 &amp;amp; &#x26; &#12354;&#55357;&#56832; </title><p>本文</p>', { 'content-type': 'text/html; charset=utf-8' }),
  '/no-title': (req, res) => html(res, '<p>題名なし</p>'),
  '/xhtml': (req, res) => html(res, '<?xml version="1.0" encoding="UTF-8"?><html><title>xhtml</title></html>', { 'content-type': 'Application/XHTML+xml' }),
  '/chunked': (req, res) => { res.writeHead(200, { 'content-type': 'text/html' }); res.write('<title>分け'); setTimeout(() => res.end('て送る</title>'), 20); },
  '/until-close': (req, res) => { res.useChunkedEncodingByDefault = false; res.writeHead(200, { 'content-type': 'text/html', connection: 'close' }); res.end('<title>閉じるまで</title>'); },
  '/sjis-header': (req, res) => html(res, wrap('', SHIFT_JIS_TITLE), { 'content-type': 'text/html; charset="Shift_JIS"' }),
  '/sjis-meta': (req, res) => html(res, wrap('<meta http-equiv="Content-Type" content="text/html; charset=x-sjis">', SHIFT_JIS_TITLE)),
  '/euc': (req, res) => html(res, wrap("<META CHARSET = 'EUC-JP'>", EUC_TITLE)),
  '/latin': (req, res) => html(res, wrap('', Buffer.from([0x63, 0x61, 0x66, 0xe9, 0x80])), { 'content-type': 'text/html;charset=iso-8859-1' }),
  '/unknown-charset': (req, res) => html(res, '<title>x</title>', { 'content-type': 'text/html; charset=no-such' }),
  '/hop1': redirect('/hop2?a=1', 301), '/hop2': redirect(`${base}/plain?from=hop`, 307),
  '/loop': redirect('/loop'), '/no-location': redirect(undefined), '/bad-location': redirect('http://[bad/'),
  '/to-private': redirect('http://127.0.0.1:9/admin'), '/to-metadata': redirect('//169.254.169.254/latest/'), '/to-file': redirect('file:///etc/passwd'),
  '/not-modified': (req, res) => { res.writeHead(304); res.end(); },
  '/empty': (req, res) => { res.writeHead(204); res.end(); },
  '/gone': (req, res) => { res.writeHead(410, { 'content-type': 'text/html' }); res.end('<title>x</title>'); },
  '/json': (req, res) => html(res, '{}', { 'content-type': 'application/json' }),
  '/no-type': (req, res) => { res.writeHead(200); res.end('x'); },
  '/gzip': (req, res) => html(res, gzipSync('<title>x</title>'), { 'content-encoding': 'gzip' }),
  '/identity': (req, res) => html(res, '<title>identity</title>', { 'content-encoding': 'identity' }),
  '/just-fits': (req, res) => html(res, `<title>ちょうど</title>${' '.repeat(LIMIT - 27)}`),
  '/declared-too-large': (req, res) => html(res, Buffer.alloc(LIMIT + 1, 0x20)),
  '/chunked-too-large': (req, res) => { res.writeHead(200, { 'content-type': 'text/html' }); res.on('error', () => {}); res.write(Buffer.alloc(LIMIT, 0x20)); res.end('x'); },
  '/hang-up': (req, res) => res.destroy(),
  '/shared': (req, res) => html(res, '<title>共有した</title>'), '/shared-text': (req, res) => html(res, '<title>文の中</title>'),
});

export async function setup() {
  const outside = await startOutside(pages);
  if (!outside) {
    console.log(`note fetch-page: ${OUTSIDE_ADDRESS} がこの端末に無いので、取りに行けるものは比べていない (lib/outside.mjs)`);
    return { requests: withoutOutside, stop: async () => {} };
  }
  const { base } = outside;
  const tls = await startOutsideTls((req, res) => html(res, '<title>暗号の先</title>'));
  const paths = Object.keys(pages(base)).filter((path) => !path.startsWith('/shared'));
  return {
    check: outside.check,
    env: tls.env,
    stop: () => Promise.all([outside.stop(), tls.stop()]),
    requests: [
      ...withoutOutside,
      ...paths.map((path) => fromUrl(base + path)),
      fromUrl(`${base}/missing`), fromUrl('http://198.51.100.7:1/', '誰も待っていない'), fromUrl(`${base}/plain`, '2 度目'), fromUrl(`${base}/plain?q=日本語 x#frag`),
      { method: 'POST', path: '/api/bookmarks/2/resummarize', mask: ['queueDepth'] },
      { method: 'POST', path: '/api/bookmarks/2/resummarize', body: 'x', headers: { 'content-type': 'text/plain' }, mask: ['queueDepth'], note: '本文の種類は問わない' },
      refused({ method: 'POST', path: '/api/bookmarks/2/resummarize', headers: { origin: 'https://evil.example' }, note: 'ほかのサイトから' }),
      fromUrl(tls.url('trusted')),
      // 新しい Node.js は、起動の引数の案内を後ろに足す
      { ...fromUrl(tls.url('unknown'), '知らない証明書'), intended: (body) => ({ error: body.error.replace(/; if the root CA is installed locally.*/, '') }) },
      { ...fromUrl(tls.url('misnamed'), '別の相手の証明書'), intended: (body) => ({ error: body.error.replace(/Hostname\/IP does not match.*/, 'IP address mismatch') }) },
      share({ url: `${base}/shared`, title: '題名' }), saved(`${base}/shared`),
      share({ title: 'x', text: `これ見て ${base}/shared-text).` }), saved(`${base}/shared-text`),
      { path: '/api/queue', note: '要約が終わるまで待つ', until: (body) => body.depth === 0 },
      { path: '/api/export', method: 'POST', body: { ids: [...Array(20).keys()] } },
    ],
  };
}
