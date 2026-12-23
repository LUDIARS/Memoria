// ディグ: 検索エンジンの結果のページ (偽の Web サーバ)、LLM への 2 つの依頼、段階ごとに書かれる行。返事は、調べたい文に書いた印で決める
import { ECHO_CLAUDE, replyMark, saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';
import { startOutside } from '../lib/outside.mjs';
import { allJobsDone, maskRow, maskUnreadable } from '../lib/waiting.mjs';

const shim = new URL('../fixtures/search-shim.mjs', import.meta.url).href;

const wrapped = (url) => `//duckduckgo.com/l/?uddg=${encodeURIComponent(url)}&amp;rut=abc`;
const DUCKDUCKGO = `<!doctype html><html><body><h2 class="result__title"><a href="https://outside.test/">外</a></h2>
  <div class="result results_links"><h2 class="result__title"><a rel="nofollow" class="result__a" href="${wrapped('https://A.test/日本語?q=1&b=2#x')}"> 一つ <b>目</b>&amp;<br>改行 </a></h2><a class="result__snippet" href="#"> 抜き <b>書き</b> </a></div>
  <div class="\tresult\n"><div class="result__title x"><span><a href="https://b.test/plain">題名の中の、class の無いリンク</a></span></div></div>
  <div class="result"><a class="result__a" href="/y.js?ad=1">広告</a><div class="result__snippet">${'長い抜き書き😀'.repeat(100)}</div></div>
  <div class="result"><a class="result__a" href="//duckduckgo.com/l/?uddg=%25E0%25A4">壊れた行き先</a></div>
  <div class="result"><a class="result__a" href="//duckduckgo.com/l/?uddg=ftp%3A%2F%2Fx.test">ftp</a></div>
  <div class="result"><a class="result__a" href="https://duckduckgo.com/l/?x=1">包んでいない</a></div>
  <div class="result"><a class="result__a" href="${wrapped('https://c.test/a+b?x=100%25')}">足し算</a></div>
  <div class="result"><a class="result__a" href="https://no-title.test/"> </a></div><div class="result">リンクなし</div><div class="Result"><a class="result__a" href="https://upper.test/">x</a></div>
  <div class="result">外側<div class="result"><a class="result__a" href="https://nested.test/">入れ子</a></div></div>
  <div class="result"><a class="result__a" href="javascript:alert(1)">script</a></div><div class="result"><a class="result__a">href なし</a></div>
  ${Array.from({ length: 8 }, (_, index) => `<div class="result"><a class="result__a" href="https://more.test/${index}">続き ${index}</a></div>`).join('')}`;
const BING = `<html><body><ol id="b_results"><li class="b_algo"><h2><a href="https://bing-a.test/">B 一つ目</a></h2><div class="b_caption"><span>前</span><p>抜き書き &lt;p&gt;</p></div></li>
  <li class="b_algo x"><h2>題<span><a href="http://bing-b.test/?a=1&amp;b=2">B 二つ目</a></span></h2><div class="b_caption"><div class="b_lineclamp4">4 行</div></div></li>
  <li class="b_algo"><h2><a href="/relative">相対</a></h2></li><li class="b_ad"><h2><a href="https://ad.test/">広告</a></h2></li>
  <li class="b_algo"><a href="https://no-heading.test/">見出しの外</a></li><li class="b_algo"><h2><a href="https://list.test/">一覧</a></h2><ul class="b_dList"><li>項目</li></ul></li>
  <div><li class="b_algo"><h2><a href="https://deeper.test/">直下でない</a></h2></li></div></ol><li class="b_algo"><h2><a href="https://outside.test/">外</a></h2></li></body></html>`;

const page = (html) => (req, res) => { res.writeHead(200, { 'content-type': 'text/html; charset=utf-8' }); res.end(html); };
const asked = (req) => new URL(req.url, 'http://x').searchParams.get('q');
const pages = () => ({
  '/html/': (req, res) => {
    if (asked(req).includes('DDG が失敗')) { res.writeHead(503); res.end(DUCKDUCKGO); return; }
    page(/DDG が空|どちらも空/.test(asked(req)) ? '<html></html>' : DUCKDUCKGO)(req, res);
  },
  '/search': (req, res) => page(asked(req).includes('どちらも空') ? '' : BING)(req, res),
});

const SOURCE = { url: ' https://a.test/1 ', title: ' 題名 ', snippet: ' 抜き書き ', topics: [' AI ', '', 5, null, 'ＧＰＵ', 'ai', 'Ä', '七つ目'] };
const GOOD = {
  query: 5, summary: ' 概要 ', sources: [SOURCE, { url: 'ftp://x' }, { url: 'http://b.test/', title: '', topics: 'x' }, '文字列', { url: 5 }],
  ai_overview: ' 概観 ', results: [{ title: ' t ', url: ' https://R.test/x ', snippet: null }, { url: 'https://日本語.jp/', domain: ' 書いてある ' }, { url: 'x' }, { url: 'https://' }, 5],
};
const more = (from, count) => ({ summary: '', sources: Array.from({ length: count }, (_, index) => ({ url: `https://more.test/${from + index}`, topics: [`語${(from + index) % 20}`, `語${index}`, '共通'] })), results: [] });

const QUERIES = [
  ['普通に調べる', GOOD, { theme: ' AI の話 ' }],
  ['続きを調べる', more(0, 12), { theme: 'AI の話', search_engine: 'google' }],
  ['もう一つ', more(10, 25), { theme: 'AI の話', search_engine: 'bing' }],
  ['まとめて', GOOD, { theme: 'AI の話', search_engine: 'brave', origin: { kind: 'review', repo: 'o/r', date: '2026-01-02', file: 'a/b.ts' } }],
  ['DDG が失敗。別', `\`\`\`json\n${JSON.stringify(GOOD)}\n\`\`\``, { search_engine: 'duckduckgo', origin: { kind: 'review', repo: 'o/r', date: '2026-1-2', file: 'x' } }],
  ['DDG が空', '```\n[1]\n```', { search_engine: 'constructor', origin: { kind: 'other', repo: 'o/r', date: '2026-01-02', file: 'x' } }],
  ['どちらも空', `前置き {"summary": 値} ${'あ'.repeat(600)}`, { search_engine: 5, origin: { kind: 'review', repo: 'o/r', date: '2026-01-02' } }],
  ['出典が無い', { summary: 'x', results: 'x' }],
  ['null が混ざる', { sources: [null], results: [null, { url: 'https://x.test/' }] }],
  ['空の返事', ''],
  ['null だけ', 'null', { origin: 'review' }],
  ['出典が空', { sources: [], results: [] }, { theme: ' \n' }],
];
const THEMES = [
  'Rust の非同期ランタイムについて教えて。詳しく', 'https://a.test/x を調べて', 'http:// だけ', '  \n  ', 'WebGPU　とは？', 'GPUに関してまとめて', 'Vulkanに関してしてほしい', 'について教えて', '料理の話',
  'お願い', 'node.js の件', 'a\nb', `${'長'.repeat(28)}😀${'い'.repeat(9)}`, 'https://x.test/1\u3000次 HTTPS://y.test', '続きの件について',
];
const post = (path, body, extra = {}) => ({ method: 'POST', path, body, ...extra });
const start = ([query, reply, more = {}]) => post('/api/dig', { query: `${query}\n${replyMark(reply)}`, ...more });
// 3 つの段階がすべて行に入るまで待つ
const finished = (id, { preview = true, raw = true } = {}) => ({
  path: `/api/dig/${id}`, until: (row) => row.status !== 'pending' && (!preview || row.preview) && (!raw || row.raw_results), rewrite: maskUnreadable,
});
const get = (...paths) => paths.map((path) => ({ path: encodeURI(path) }));

const BAD_STARTS = [{}, 'null', '[]', '"文字"', '壊れた', { query: '' }, { query: 5 }].map((body) => post('/api/dig', body));
// 並びと最後の文は作った秒で決まるので、いま作った行が混ざるところでは比べない (missing で比べる)
const themes = (body) => {
  const { items } = JSON.parse(body);
  return JSON.stringify(items.map(({ last_query: _, ...item }) => item).sort((a, b) => (a.theme < b.theme ? -1 : 1)));
};
const READS = [
  { path: '/api/dig/themes', rewrite: themes },
  ...get('/api/dig/engines', '/api/dig', '/api/dig?theme=AI の話', '/api/dig?theme=', '/api/dig?theme=無い', '/api/dig/999', '/api/dig/x', '/api/dig/1.0'),
  ...get('', '?repo=o/r&date=2026-01-02&file=a/b.ts', '?repo=o/r&date=2026-1-2&file=x', '?repo=o/r&date=2026-01-02', '?repo=o/r&date=2026-01-02&file=none').map(({ path }) => ({ path: `/api/dig/by-review${path}` })),
  ...['1', 'abc', '999', '1.5', 'Infinity', '1'].map((id) => ({ method: 'DELETE', path: `/api/dig/${id}` })),
  ...[{}, 'null', { urls: 'x' }, { urls: [] }, { urls: ['https://known.test/', 'ftp://x', 5, null, 'http://127.0.0.1/'] }].map((body) => post('/api/dig/2/save', body)),
  { path: '/api/dig/themes', rewrite: themes }, ...get('/api/dig'),
];

const settings = (db, api, scene) => db.exec(`INSERT INTO app_settings (key, value) VALUES ('llm.dig.provider', 'gamma'), ('llm.dig_preview.provider', 'gamma'), ('llm.gamma.base_url', '${api.base}/${scene}/v1')`);
const seedWith = (api, scene) => (db) => {
  settings(db, api, scene);
  db.exec(`INSERT INTO bookmarks (id, url, title, html_path, status) VALUES (1, 'https://known.test/', '前からある', 'x.html', 'done');
    INSERT INTO dig_sessions (id, query, theme, status, result_json, created_at) VALUES (1, '前の調査', 'AI の話', 'done', '{oops', '2026-01-01 00:00:00'), (2, '途中で終わった', 'AI の話', 'pending', NULL, '2026-01-02 00:00:00'), (3, 'テーマ無し', '', 'done', '{"sources":[]}', '2026-01-03 00:00:00')`);
};

const seedOld = (db) => db.exec(`INSERT INTO dig_sessions (id, query, theme, status, error, result_json, preview_json, raw_results_json, created_at, origin_kind, origin_repo, origin_date, origin_file) VALUES
  (1, 'a', '後のテーマ', 'done', NULL, '{"sources":[{"url":"https://a.test/"}]}', '{oops', '{"engine":"bing"}', '2026-01-01 00:00:00', 'review', 'o/r', '2026-01-02', 'a/b.ts'),
  (2, 'b', '先のテーマ', 'error', 'だめ', NULL, NULL, NULL, '2026-01-05 00:00:00', 'review', 'o/r', '2026-01-02', 'a/b.ts'),
  (3, 'c', '後のテーマ', 'pending', NULL, NULL, NULL, NULL, '2026-01-03 00:00:00', NULL, NULL, NULL, NULL), (4, 'd', '', 'done', NULL, 'null', NULL, NULL, '2026-01-09 00:00:00', NULL, NULL, NULL, NULL)`);

// 全文検索の番号は書いた回数で進むので、並んで走る段階がどの順に済んだかで変わる
const fixRow = (table, row) => maskRow(table === 'clever_search_sources' ? { ...row, id: 0 } : row);

async function setupWith(scene, requests) {
  const api = await startFakeApi();
  const outside = await startOutside(pages, { headers: ['user-agent', 'accept', 'accept-language'] });
  if (!outside) console.log('note dig: 偽の Web サーバの番地がこの端末に無いので、検索結果のページは比べていない (lib/outside.mjs)');
  const base = outside?.base ?? 'http://198.51.100.7:1';
  return {
    requests: outside ? requests : requests.map((item) => (item.until && item.path !== allJobsDone.path ? { ...item, until: (row) => row.status !== 'pending' } : item)),
    seed: seedWith(api, scene), fixRow,
    env: { MEMORIA_DUCKDUCKGO_BASE: base, MEMORIA_BING_BASE: base, NODE_OPTIONS: `--import ${shim}` },
    check: () => [...api.unpaired(), ...(outside?.check() ?? [])],
    stop: async () => { api.close(); await outside?.stop(); },
  };
}

const FIRST_ID = 4;
const expectations = QUERIES.map(([name], index) => finished(FIRST_ID + index, { preview: !['DDG が空', 'どちらも空', 'null が混ざる', '空の返事', 'null だけ'].includes(name), raw: name !== 'どちらも空' }));
export const notices = true;
export const setup = () => setupWith('scripted', [
  ...BAD_STARTS, ...QUERIES.map(start), allJobsDone, ...expectations, ...THEMES.map((query) => post('/api/dig', { query })), { ...allJobsDone },
  ...THEMES.filter((query) => query).map((_, index) => finished(FIRST_ID + QUERIES.length + index, { preview: false })), ...READS,
]);
export const variants = [
  {
    name: 'claude-args', seed: (db) => saveSettings(db, { ...ECHO_CLAUDE, 'llm.dig_preview.model': 'haiku' }),
    setup: async () => {
      const { seed: _, ...rest } = await setupWith('scripted', [start(['引数を見る', '', { theme: 'x', search_engine: 'bing' }]), allJobsDone, finished(1)]);
      return rest;
    },
  },
  { name: 'llm-fails', setup: () => setupWith('fails', [start(['失敗する', '']), allJobsDone, finished(FIRST_ID, { preview: false })]) },
  { name: 'old-rows', seed: seedOld, requests: [...get('/api/dig/themes'), ...READS] },
];
