// ふるさと納税: 設定と試算・返礼品・気になる品・AI の提案と、ユーザーアプリの一覧と傾向。表は最初の要求で作られる
import { replyMark, saveSettings, startFakeApi, ECHO_CLAUDE } from '../lib/fake-llm-api.mjs';
import { openWith } from '../lib/db-shape.mjs';

const BASE = '/plugins/furusato-nozei';
// Node 版は、アプリの応答だけ「溜めない」の見出しが付かない。C++ 版はほかの経路と同じに付ける
const unstored = { intendedHeaders: (headers) => ({ 'cache-control': 'no-store', ...headers }) };
const get = (path, note) => ({ path: encodeURI(BASE + path), note, ...unstored });
// 本文が JSON の null のとき、Node 版は理由の無い 500、C++ 版は 400 と理由
const refusesNull = { intendedReply: (node, cpp) => (node.status === 500 && JSON.parse(cpp.body).ok === false ? { status: 400, headers: { ...node.headers, 'content-type': 'application/json' }, body: cpp.body } : {}) };
const send = (method, path, body, more) => ({ method, path: BASE + path, body, ...unstored, ...(body === 'null' && refusesNull), ...more });
const post = (path, body) => send('POST', path, body);
const patch = (path, body) => send('PATCH', path, body);
const remove = (path) => send('DELETE', path);

const BROKEN = ['{', '[]', '"x"', '5', 'null', undefined];
const apps = [{ path: '/api/plugins' }, { path: '/api/plugin-packages/catalog' }];
const reload = (id) => ({ method: 'POST', path: `/api/plugins/${id}/reload` });
const trends = (query, id = 'furusato-nozei') => ({ path: `/api/plugins/${id}/trends${query}` });

// 前の画面 (index.html と app.js) は、C++ 版では新しい画面への転送になる。ui-userapps で見る
const pages = [
  ...['/api/gifts', '/nothing', '/api', '/api/gifts/', '/api/bookmarks/1', '//'].map((path) => get(path)), { path: '/plugins/other' }, { path: '/plugins/other/api/gifts' }, { path: '/plugins' }, { path: '/plugins/' }, { path: '/plugins/furusato' },
  send('POST', '', {}), send('POST', '/api/summary', {}), send('PUT', '/api/settings', {}),
];
const numbers = [0, -1, 1.5, 1.49, -0.4, 5_000_000, 12_345_678.9, 1e15, 1e300, '5', null, true];
const settings = [
  get('/api/settings'), ...BROKEN.map((body) => post('/api/settings', body)), ...numbers.flatMap((n) => ['annual_income_yen', 'dependents_general', 'dependents_specific', 'other_deductions_yen', 'social_insurance_rate'].map((key) => post('/api/simulate', { [key]: n }))),
  ...['spouse_deduction', 'single', 'x', null, 5].map((marital_status) => post('/api/simulate', { marital_status, annual_income_yen: 7_000_000 })), ...BROKEN.map((body) => post('/api/simulate', body)),
  ...[0, 1_000_000, 1_625_000, 1_625_001, 1_800_000, 2_500_000, 3_600_000, 3_600_001, 5_000_000, 6_600_000, 6_600_001, 8_500_000, 8_500_001, 12_000_000, 20_000_000, 45_000_000, 100_000_000].flatMap((annual_income_yen) => [
    post('/api/simulate', { annual_income_yen }), post('/api/simulate', { annual_income_yen, marital_status: 'spouse_deduction', dependents_general: 1, dependents_specific: 2, social_insurance_rate: 0.1432, other_deductions_yen: 123_456 }),
  ]),
  get('/api/summary'), post('/api/settings', { annual_income_yen: 7_123_456.7, marital_status: 'spouse_deduction', dependents_general: 1.2, dependents_specific: 0, social_insurance_rate: 0.9, other_deductions_yen: 10_000, id: 5, updated_at: 'x', 知らない: 1 }), get('/api/settings'), post('/api/settings', { social_insurance_rate: -1 }), post('/api/settings', { annual_income_yen: 6_000_000, social_insurance_rate: 0.15 }), get('/api/summary'),
];

const gift = (more) => ({ municipality: '北海道別海町', product_name: 'ホタテ', amount_yen: 14_000, donated_at: '2026-02-03', year: 2026, ...more });
const gifts = [
  get('/api/gifts'), ...BROKEN.map((body) => post('/api/gifts', body)), ...[{ municipality: ' ' }, { municipality: 5 }, { product_name: '' }, { product_name: undefined }, { amount_yen: 0 }, { amount_yen: -5 }, { amount_yen: 0.4 }, { amount_yen: '14000' }, { amount_yen: null }].map((more) => post('/api/gifts', gift(more))),
  ...[
    {}, { municipality: '  宮崎県都城市 ', product_name: ' 肉 😀 ', amount_yen: 9_999.5, category: '肉', expected_ship_start: '2099-01-01', expected_ship_end: '2099-02-01', source_url: 'https://a.test/?a=1&b=2', image_url: '', memo: '改行\nと"引用"' }, { year: 2025.5, donated_at: '2025-12-31', arrived_at: '2026-01-10' }, { year: undefined, donated_at: undefined }, { year: '2024', donated_at: 5, category: 5, memo: null, arrived_at: {} }, { year: 0 }, { amount_yen: 1e12, year: 2025 },
  ].map((more) => post('/api/gifts', gift(more))),
  ...['', '?year=2026', '?year=2025', '?year=', '?year=x', '?year=Infinity', '?year=1999', '?year=2026.0'].flatMap((query) => [get(`/api/gifts${query}`), get(`/api/summary${query}`)]),
  ...['1', '2', '999', 'x', '1.0', '1.5', ' ', '0x1', '-1'].map((id) => get(`/api/gifts/${id}`)),
  ...BROKEN.map((body) => patch('/api/gifts/1', body)), ...[{ arrived_at: '2026-03-01' }, { arrived_at: null }, { memo: 'x', category: null, 知らない: 1 }, { product_name: '' }, { amount_yen: 15_000.6, year: 2027.4 }, { amount_yen: '5', year: null }, { memo: 5 }, { donated_at: '2020-01-01', source_url: 'u', image_url: 'i', expected_ship_start: '2098-01-01', expected_ship_end: null }].map((body) => patch('/api/gifts/1', body)),
  patch('/api/gifts/999', { memo: 'x' }), patch('/api/gifts/x', { memo: 'x' }), patch('/api/gifts/999', {}), patch('/api/gifts/2', {}), remove('/api/gifts/3'), remove('/api/gifts/3'), remove('/api/gifts/x'), get('/api/gifts'), get('/api/summary?year=2027'),
];

const bookmark = (n, more) => ({ url: `https://furusato.test/${n}`, product_name: `品 ${n}`, ...more });
const extension = { origin: 'chrome-extension://abcdefghijklmnop' };
const bookmarks = [
  get('/api/bookmarks'), ...BROKEN.map((body) => post('/api/bookmarks', body)), ...[{ url: '' }, { url: 5 }, { product_name: ' ' }, { product_name: null }].map((more) => post('/api/bookmarks', bookmark(0, more))),
  post('/api/bookmarks', bookmark(1, { site: 'ふるさとチョイス', municipality: '北海道別海町', amount_yen: 14_000.4, image_url: 'https://i.test/a.jpg', category: '魚介', memo: null })), post('/api/bookmarks', bookmark(1, { product_name: '同じ URL' })), post('/api/bookmarks', bookmark(2, { url: '  https://furusato.test/2 ', amount_yen: '5000', site: 5 })), post('/api/bookmarks', bookmark(3)), post('/api/bookmarks', bookmark(4, { municipality: '' })), post('/api/bookmarks', bookmark(5)),
  send('POST', '/api/bookmarks', bookmark('拡張'), { headers: extension, note: '拡張から、鍵なしで', intended: () => ({ error: 'bookmark authorization required' }) }), send('POST', '/api/bookmarks', bookmark('外'), { headers: { origin: 'https://evil.example' } }), send('OPTIONS', '/api/bookmarks', undefined, { headers: { ...extension, 'access-control-request-method': 'POST' } }), { ...get('/api/bookmarks'), headers: { host: 'evil.example' } },
  ...['', '?status=watching', '?status=donated', '?status=x', '?status='].map((query) => get(`/api/bookmarks${query}`)),
  ...BROKEN.filter((body) => body === 'null').map((body) => patch('/api/bookmarks/1', body)), patch('/api/bookmarks/1', { status: 'dismissed' }), patch('/api/bookmarks/1', { status: 'watching', memo: 'メモ' }), patch('/api/bookmarks/3', { status: 'dismissed', memo: '' }), post('/api/bookmarks', bookmark(3, { product_name: '見送ったものと同じ URL' })),
  patch('/api/bookmarks/1', { status: 'donated', amount_yen: 14_000.6, expected_ship_start: '2099-05-01', donated_at: '2026-04-01', year: 2026 }), patch('/api/bookmarks/2', { status: 'donated', amount_yen: 100, municipality: '町', donated_at: 5, expected_ship_end: '2099-06-01' }), patch('/api/bookmarks/4', { status: 'donated', amount_yen: 0 }), patch('/api/bookmarks/5', { status: 'donated', amount_yen: '5', memo: 'x' }), patch('/api/bookmarks/999', { status: 'donated', amount_yen: 5 }), patch('/api/bookmarks/999', { status: 'watching', memo: 'x' }), patch('/api/bookmarks/x', { status: 'donated', amount_yen: 5 }),
  remove('/api/bookmarks/5'), remove('/api/bookmarks/5'), remove('/api/bookmarks/x'), get('/api/bookmarks'), get('/api/gifts'), get('/api/summary?year=2026'),
];

const trendReads = ['', '?series=furusato_donation_yen', '?series=x', '?series=', '?since=2026-02-01T00:00:00.000Z', '?limit=2', '?limit=0', '?limit=-1', '?limit=99999', '?limit=1.5', '?limit=x', '?series=a&since=2026-01-02&limit=1'].map((query) => trends(query));
const suggesting = [
  get('/api/suggestions/latest'), ...['  提案 ', '', ' \n '].flatMap((reply) => [post('/api/bookmarks', bookmark(`印${reply}`, { memo: null, product_name: `品 ${replyMark(reply)}`, amount_yen: 1_234_567 })), post('/api/suggest', { year: 2026 })]),
  post('/api/suggest', { year: 1999.6 }), post('/api/suggest', {}), post('/api/suggest', '{'), post('/api/suggest', 'null'), ...['', '?year=2026', '?year=2000', '?year=x', '?year=1998'].map((query) => get(`/api/suggestions/latest${query}`)),
];

const shapes = (server, serverDir) => {
  const db = openWith(serverDir)(server.dbPath, { readonly: true });
  try { return JSON.stringify(db.prepare("SELECT type, name, tbl_name, sql FROM sqlite_schema WHERE name LIKE '%furusato%' ORDER BY name").all(), null, 1); } finally { db.close(); }
};

function seed(db) {
  const insert = db.prepare('INSERT INTO plugin_trends (plugin_id, series, value, unit, at) VALUES (?, ?, ?, ?, ?)');
  for (const [index, series] of ['a', 'b', 'a', 'furusato_donation_yen', 'ん', 'a'].entries()) insert.run(index === 5 ? 'other' : 'furusato-nozei', series, index + 0.5, index % 2 ? '円' : null, `2026-0${3 - Math.min(index, 2)}-01T00:00:00.000Z`);
}

export async function setup({ serverDir }) {
  const api = await startFakeApi();
  return {
    // 寄付を足したときの傾向は、同じミリ秒に入ると並びが揺れるので、足す前に見る
    requests: [...apps, reload('furusato-nozei'), reload('none'), ...trendReads, trends('', 'other'), trends('', '%E3%81%AA%E3%81%97'), ...pages, ...apps, reload('furusato-nozei'), ...settings, ...gifts, ...bookmarks, ...suggesting],
    seed: (db) => { seed(db); saveSettings(db, { 'llm.plugin_llm.provider': 'gamma', 'llm.gamma.base_url': `${api.base}/scripted/v1` }); },
    watch: (_ports, servers) => ({ finish: () => (shapes(servers[0], serverDir) === shapes(servers[1], serverDir) ? [] : [`表の形:\n${shapes(servers[0], serverDir)}\n${shapes(servers[1], serverDir)}`]) }),
    // C++ 版は、気になる品を寄付にしたときも傾向へ残す
    fixRow: (table, row) => (table === 'app_http_errors' && row.status === 500 && row.path.startsWith(BASE) ? { ...row, status: 400 } : table === 'plugin_trends' && row.series === 'furusato_donation_yen' && [14_001, 100].includes(row.value) ? null : row),
    check: () => api.unpaired(), stop: () => api.close(),
  };
}

const many = Array.from({ length: 45 }, (_, index) => post('/api/gifts', gift({ product_name: `品 ${index}`, donated_at: `2026-01-${10 + index % 20}`, amount_yen: 1000 + index, category: index % 3 ? null : '米' })));
export const variants = [
  { name: 'llm-default', seed: (db) => saveSettings(db, ECHO_CLAUDE), requests: [get('/api/settings'), post('/api/settings', { annual_income_yen: 5_000_000 }), ...many, post('/api/bookmarks', bookmark(1)), post('/api/suggest', { year: 2026 })] },
  {
    name: 'llm-fails',
    setup: async () => {
      const api = await startFakeApi();
      return { requests: [post('/api/suggest', {}), get('/api/suggestions/latest')], seed: (db) => saveSettings(db, { 'llm.plugin_llm.provider': 'gamma', 'llm.gamma.base_url': `${api.base}/fails/v1` }), check: () => api.unpaired(), stop: () => api.close() };
    },
  },
];
