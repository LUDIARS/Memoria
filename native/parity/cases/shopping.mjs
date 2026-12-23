// 買い物: 設定の確かめ方、毎日の一覧、いちばん安い品の検索。店は偽の Web サーバ (lib/outside.mjs)。ページの読み方は llm.mjs の shopping で比べる
import { gzipSync } from 'node:zlib';

import { startOutside } from '../lib/outside.mjs';

const LIMIT = 4 * 1024 * 1024;
const offer = (name, price, more = '') => `<article><h2>${name}</h2><a href="/item?n=${price}">x</a><b class="price">${price}円</b>${more}</article>`;
const page = (body, headers = {}, status = 200) => (req, res) => { res.writeHead(status, { 'content-type': 'text/html; charset=utf-8', ...headers }); res.end(body); };
const redirect = (location) => page('', location === undefined ? {} : { location }, 302);

const pages = (base) => ({
  '/rice': page([offer('米 高い', 3000), offer('米 安い', 1000, '送料 500円'), offer('米 送料込み', 1200, '送料無料 50%OFF'), offer('パン', 100)].join('')),
  '/search': (req, res) => page(offer(`米 ${decodeURIComponent(req.url.split('?')[1] ?? '')}`, 700, '送料: 100円'))(req, res),
  '/many': page(Array.from({ length: 30 }, (_, i) => offer(`米 ${i}`, 900 - i)).join('')),
  '/sjis': page(Buffer.concat([Buffer.from('<meta charset=x-sjis><article><h2>'), Buffer.from([0x95, 0xc4, 0x81, 0x40, 0x93, 0xfa, 0x96, 0x7b]), Buffer.from('</h2><b class="price">5'), Buffer.from([0x89, 0x7e]), Buffer.from('</b></article>')]), { 'content-type': 'text/html' }),
  '/moved': redirect(`${base}/deep/rice?from=moved`), '/deep/rice': page(offer('米 移った先', 800)), '/loop': redirect('/loop'), '/nowhere': redirect(undefined), '/private': redirect('http://127.0.0.1:9/x'),
  '/empty': page('<p>品は無い</p>'), '/gone': page('x', {}, 410), '/json': page('{}', { 'content-type': 'application/json' }), '/no-type': (req, res) => { res.writeHead(200); res.end(offer('米 種類なし', 650)); }, '/xhtml': page(offer('米 xhtml', 640), { 'content-type': 'Application/XHTML+xml' }),
  '/gzip': page(gzipSync('x'), { 'content-encoding': 'gzip' }), '/charset': page('x', { 'content-type': 'text/html; charset=no-such' }), '/huge': page('x'.repeat(LIMIT + 1), { 'content-length': String(LIMIT + 1) }), '/huge-chunked': (req, res) => { res.writeHead(200, { 'content-type': 'text/html' }); res.write('x'.repeat(LIMIT)); res.end('xx'); },
});

const source = (id, pageUrl, more) => ({ id, name: `店 ${id}`, kind: 'online', pageUrl, searchUrlTemplate: null, shippingMode: 'page', flatShippingYen: null, enabled: true, ...more });
const config = (sources, more) => ({ defaultsVersion: 2, enabled: true, refreshHour: 7, maxItemsPerSource: 6, sources, ...more });
const put = (body, note) => ({ method: 'PUT', path: '/api/shopping/config', body, note });
const search = (query, note) => ({ method: 'POST', path: '/api/shopping/search', body: { query }, note });
const refresh = { method: 'POST', path: '/api/shopping/deals/refresh' };
const [getConfig, getDeals] = [{ path: '/api/shopping/config' }, { path: '/api/shopping/deals' }];

const one = (more) => config([source('a', 'https://a.test/', more)]);
const numbers = [-1, 1.5, 24, 1e20, -1e20, '7', null];
const longText = 'あ'.repeat(81);
/** 設定の間違い。URL として読めないものは、Node 版では 500 になるので、ここでは送らない (単体テストで確かめる)。 */
const badConfigs = [
  null, 5, 'null', [], {}, { ...config([]), enabled: 'x', sources: {} }, ...numbers.flatMap((value) => [config([], { refreshHour: value }), config([], { maxItemsPerSource: value }), config([], { defaultsVersion: value }), one({ flatShippingYen: value })]), config([], { defaultsVersion: undefined, x: 1 }),
  config([null, 5, [], {}]), ...['', ' ', ' a ', longText, 'あ', 5, 'a b', 'a'.repeat(80)].flatMap((value) => [one({ id: value }), one({ name: value })]), one({ kind: 'x', shippingMode: 5 }), one({ kind: undefined }), one({ enabled: 1 }),
  ...['ftp://a.test/{query}', ' https://a.test/ ', 'https:a.test', 'javascript:1', 5, null, undefined, 'HTTPS://A.test/日本 語?{query}'].flatMap((value) => [one({ pageUrl: value }), one({ searchUrlTemplate: value })]),
  one({ shippingMode: 'flat' }), one({ shippingMode: 'flat', flatShippingYen: 0 }), one({ shippingMode: 'flat', name: '' }), one({ shippingMode: 'flat', kind: 'x' }), one({ shippingMode: 'flat', flatShippingYen: 1.5 }), one({ flatShippingYen: 1_000_001 }),
  config([source('a', 'https://a.test/'), source(' a ', 'https://b.test/'), source('b', 'https://a.test/', { shippingMode: 'flat' })]), config([source('a', 'https://a.test/'), source('a', 'https://a.test/')], { refreshHour: 30 }), config([source('a', 'https://a.test/'), source('a', 'https://a.test/')], { refreshHour: 'x' }),
  config(Array.from({ length: 31 }, (_, i) => source(`s${i}`, 'https://a.test/'))), config(Array.from({ length: 32 }, () => source('s', 'https://a.test/', { kind: 'x' }))),
];
const upgrades = [config([], { defaultsVersion: 0 }), config([source('yahoo-shopping', 'https://mine.test/')], { defaultsVersion: 0 }), config([source('a', 'https://a.test/')], { defaultsVersion: 1 }), config(Array.from({ length: 29 }, (_, i) => source(`s${i}`, 'https://a.test/')), { defaultsVersion: 1 }), config([], { maxItemsPerSource: 1, enabled: false })];

const settingsRequests = [getConfig, getDeals, ...badConfigs.map((body) => put(body)), put('{', '読めない本文'), ...upgrades.flatMap((body) => [put(body), getConfig]),
  search('米', '店が無い'), refresh, search(''), search(' '), search('米'.repeat(121)), search('😀'.repeat(120)), search(5), { method: 'POST', path: '/api/shopping/search', body: '{' }, { ...getConfig, headers: { host: 'evil.example' } }, { ...refresh, headers: { host: 'localhost:1', origin: 'https://evil.example' } }];

const names = ['Zeta', 'alpha', 'Beta', 'マルエツ', 'いなげや', 'イオン', '楽天', '1 番店', 'ﾔﾏﾀﾞ'];
function crawling(base) {
  const at = (path) => `${base}${path}`;
  const broken = ['/loop', '/nowhere', '/private', '/empty', '/gone', '/json', '/gzip', '/charset', '/huge', '/huge-chunked'].map((path) => source(path.slice(1), at(path)));
  const good = [source('rice', at('/rice')), source('search', at('/empty'), { searchUrlTemplate: at('/search?{query}'), shippingMode: 'flat', flatShippingYen: 50 }), source('many', at('/many'), { shippingMode: 'in_store', kind: 'flyer' }), source('sjis', at('/sjis')), source('moved', at('/moved'), { shippingMode: 'free' }), source('no-type', at('/no-type')), source('xhtml', at('/xhtml')), source('off', at('/rice'), { enabled: false })];
  const outOfReach = [source('loopback', 'http://127.0.0.1:9/'), source('unknown', 'http://no-such-host.invalid/'), source('secret', 'http://user:pass@198.51.100.7/')];
  return [
    put(config([...good, ...broken, ...outOfReach])), search(' 米 '), search('米 安い'), search('ＸＨＴＭＬ'), search('無い品'), refresh, getDeals,
    put(config([...good, ...broken], { maxItemsPerSource: 2 })), search('米'), refresh, getDeals,
    put(config(names.map((name, index) => source(`s${index}`, at(index % 2 ? '/rice' : '/many'), { name })), { maxItemsPerSource: 2 })), refresh,
    put(config(broken)), refresh, getDeals,
  ];
}

export const ownSettings = ['shopping.config'];
export async function setup() {
  const outside = await startOutside(pages, { headers: ['host', 'user-agent', 'accept', 'accept-language'] });
  if (!outside) console.log('note shopping: 偽の Web サーバの番地がこの端末に無いので、集める所は比べていない (lib/outside.mjs)');
  return { requests: [...settingsRequests, ...outside ? crawling(outside.base) : []], check: outside?.check, stop: async () => outside?.stop() };
}
export const variants = [
  { name: 'broken', setup: undefined, seed: (db) => db.exec("INSERT INTO app_settings (key, value) VALUES ('shopping.config', '{\"enabled\":1}'), ('shopping.latest_digest', 'x')"), requests: [getConfig, getDeals, search('x'), refresh] },
];
