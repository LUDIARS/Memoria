// ページ情報・ドメイン・アプリの辞書を、待ち行列から作らせる。ページは偽の Web サーバ、返事はそのページや窓の題名に書いた印で決める
import { replyMark } from './lib/fake-llm-api.mjs';

const html = (body, headers = {}, status = 200) => (req, res) => { res.writeHead(status, { 'content-type': 'text/html; charset=utf-8', ...headers }); res.end(body); };
const redirect = (location) => (req, res) => { res.writeHead(302, { location }); res.end(); };
const page = (head, reply, body = '') => `<!doctype html><html><head>${head}</head><body>${replyMark(reply)}${body}</body></html>`;
const GOOD = { summary: ' ページの説明 ', kind: '記事' };

const pages = {
  '/full': html(page(`<title> 題名\n の &amp; 途中 </title><meta name="description" content=" 説明  の\n 途中 "><meta property="og:title" content="OG 題名"><meta property="og:description" content="OG &quot;説明&quot;">
    <meta property="og:image" content="/a.png"><meta property="og:type" content="article"><script>秘密の script</script>`, GOOD, `<p>本文  の</p>\n\n<svg><text>図</text></svg><noscript>無し</noscript><p>続き</p>${'長い本文😀'.repeat(600)}`),
  { server: 'caf\u00e9/1.0', 'x-frame-options': ['DENY', 'SAMEORIGIN'] }),
  '/bare': html(replyMark({ summary: '題名なし' })),
  '/big-description': html(page('<title>x</title><META NAME="description" content=""><meta name="Description" content="大文字の名前"><meta name="description" content="2 つ目">', GOOD)),
  '/blank-description': html(page(`<title>${'題'.repeat(400)}</title><meta name="description" content="  "><meta name="Description" content="使わない"><meta property="og:title" content="${'長'.repeat(600)}">`, GOOD)),
  '/long-reply': html(page('<title>長い返事</title>', { summary: '要'.repeat(500), kind: '種'.repeat(50) })),
  '/odd-reply': html(page('<title>形の違う返事</title>', { summary: ['a', 1, null], kind: { x: 1 } })),
  '/fenced': html(page('<title>囲み</title>', `はい。\n\`\`\`json\n${JSON.stringify(GOOD)}\n\`\`\`\nどうぞ`)),
  '/not-json': html(page('<title>JSON でない</title>', '分かりません')),
  '/broken-json': html(page('<title>壊れた JSON</title>', '{"summary": "x",}')),
  '/array': html(page('<title>配列</title>', '[1]')),
  '/empty-reply': html(page('<title>空の返事</title>', '')),
  '/xhtml': html(page('<title>xhtml</title>', GOOD), { 'content-type': 'Application/XHTML+xml' }),
  '/pdf': (req, res) => { res.writeHead(200, { 'content-type': 'application/pdf' }); res.end('%PDF'); },
  '/no-type': (req, res) => { res.writeHead(200); res.end('x'); },
  '/hop': redirect('/full?hop=1'),
  '/unavailable': html('x', {}, 503), '/forbidden': html('<title>x</title>', {}, 403), '/unauthorized': html('x', {}, 401),
  '/hang-up': (req, res) => res.destroy(),
};

const app = (name, reply, ...titles) => ['application', name, [replyMark(reply), ...titles]];
const KNOWN_APP = { name: ' コード ', kind: ' WORK ', description: ' 書く ' };

export const catalogGroup = {
  name: 'catalog',
  runs: [],
  pages: () => pages,
  background: (base) => ({
    sql: `
      INSERT INTO app_settings (key, value) VALUES ${['page_summary', 'domain_classify', 'app_classify'].map((task) => `('llm.${task}.provider', 'gamma')`).join(', ')}, ('llm.gamma.base_url', '<api>/scripted/v1');
      INSERT INTO page_metadata (url, title, status) VALUES ('${base}/full?known', '前からある', 'done');
      INSERT INTO domain_catalog (domain, status) VALUES ('known.test', 'done');
      INSERT INTO applications (process_name, name, status) VALUES ('known.exe', '前からある', 'done');`,
    jobs: [
      ...Object.keys(pages).map((path) => ['page', base + path]),
      ...['/missing', '/full', '/full?known', '/full?q=日本語 x#frag'].map((path) => ['page', base + path]),
      ...['http://localhost:9/', 'http://LOCALHOST/', 'http://127.0.0.1/', 'http://127.1/', 'http://0.0.0.0/', 'http://[::1]/', 'about:blank', 'file:///etc/hosts', '', 'x', 'http://a:b@198.51.100.7/', 'http://198.51.100.7:1/'].map((url) => ['page', url]),
      ...['http://localhost/', 'not a url', 'https://KNOWN.test/x', 'https://no-such-host.invalid/a', 'https://NO-such-host.invalid:8443/b', 'mailto:a@b.test'].map((url) => ['domain', url]),
      app('Code.exe', KNOWN_APP, '二つ目', '三つ目', '四つ目は送らない'), app(' code.exe ', { ...KNOWN_APP, kind: 'editor' }), app('Code.exe', KNOWN_APP), app('known.exe', KNOWN_APP), app('  ', KNOWN_APP),
      app('a.exe', { kind: 'game' }), app('b.exe', { name: 5, kind: 'game' }), app('c.exe', { name: 'C', kind: 1, description: null }), app('d.exe', 'JSON ではない返事'), app('e.exe', '} {'), app('f.exe', `前置き {"name": oops} ${'x'.repeat(600)}`),
      app('日本語.exe', `\`\`\`\n${JSON.stringify({ name: '名', kind: 'media', description: '説' })}\n\`\`\``), ['application', 'no-title.exe', []], ['application', 'undefined-titles.exe'],
    ],
    // 失敗の理由の文だけは、JSON と通信の部品が違うので比べない (「fetch: …」と「JSON parse: …」)
    fixRow: (table, row) => row.replace(/fetch: [^"]*/, 'fetch: <理由>').replace(/(json parse: |JSON parse: )(?!Unexpected end)(?:\\.|[^"\\])*?(?= \(raw: |")/i, '$1<理由>'),
  }),
};
