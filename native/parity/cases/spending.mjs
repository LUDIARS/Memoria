// 支出: Quaestor からの取り込み・一覧と日ごとのまとめ・滞在との突き合わせ・傾向の集計・手元の LLM の助言
import { createServer } from 'node:http';
import { once } from 'node:events';

import { inUtc, makeRandom } from '../lib/samples.mjs';

const random = makeRandom(41);
const DAY_MS = 86_400_000;
const FROM = '2026-01-15';
const TO = '2026-06-30';
const isoDay = (ms) => new Date(ms).toISOString().slice(0, 10);

const PLACES = ['喫茶 "つばめ"', 'スーパー\n# 見出し', 'BOOK 店', '電気店', '動画サービス', 'a'.repeat(3), '', null, '薬局', '靴屋', 'パン屋', '駅の売店', '花屋', '(場所不明)', '酒屋'];
const SUBSCRIPTIONS = [['動画サービス', 980], ['音楽', 1480], ['保管庫', 130]];

function record(id, at, more = {}) {
  const place = random.pick(PLACES);
  const hasLocation = random.int(3) > 0;
  return {
    id: `r${id}`, privacy_class: 'sensitive.financial_location', retention_scope: 'local_only', llm_relay_scope: 'diary_only',
    source_kind: random.pick(['transaction', 'receipt']), date: isoDay(at), occurred_at: random.int(4) === 0 ? null : new Date(at).toISOString(),
    amount: random.pick([1, 50, 120, 980, 1000, 1480, 3333, 12_345, 250_000]) + random.int(7), currency: random.pick(['JPY', 'JPY', 'JPY', 'USD', 'usd', 'EUR']),
    place: {
      name: place, google_place_id: random.pick([null, 'ChIJ-x']), google_maps_url: random.pick([null, null, 'https://maps.test/?q=日本', ' https://maps.test/a\t ']),
      location: hasLocation ? { latitude: 35.6 + random.next() / 20, longitude: 139.7 + random.next() / 20, accuracy_m: random.pick([null, 0, 12.5]) } : null,
    },
    payment: random.pick([{ kind: 'credit_card', label: 'カードA' }, { kind: 'credit_card', label: 'cash' }, { kind: 'cash', label: null }, { kind: 'digital_wallet', label: '' }, { kind: 'undetermined', label: null }]),
    items: random.pick([[], [{ category: 'food', quantity: 1.5, price: -20, name: '値引き', more: '落とす' }, { name: '品', price: 300, quantity: null, category: 'undetermined' }]]),
    purchase_category: random.pick(['food', 'food', 'clothing', 'toy', 'undetermined']),
    expense: { planned: random.pick([null, true, false]), rate: random.pick([null, 0, 0.35, 1]), rule_id: random.pick([null, 3]) },
    source_refs: { transaction_id: random.pick([null, 't1']), receipt_ids: random.pick([[], ['a', 'b']]), more: 1 },
    source_updated_at: new Date(at + 60_000).toISOString(), extra: '落とす', ...more,
  };
}

const start = Date.parse(`${FROM}T00:00:00Z`);
const days = (Date.parse(`${TO}T00:00:00Z`) - start) / DAY_MS;
const RECORDS = Array.from({ length: 260 }, (_, index) => record(index, start + Math.floor(random.next() * days * DAY_MS)));
SUBSCRIPTIONS.forEach(([name, amount], which) => {
  for (let month = 1; month <= 5; month += which + 1) {
    const at = Date.parse(`2026-0${month + 1}-05T12:00:00Z`);
    RECORDS.push(record(`s${which}-${month}`, at, { amount, currency: 'JPY', place: { name, google_place_id: null, google_maps_url: null, location: null } }));
  }
});

const wrap = (records, dateFrom = FROM, dateTo = TO, more = {}) => ({
  schema_version: 1, privacy_class: 'sensitive.financial_location', retention_scope: 'local_only', llm_relay_scope: 'diary_only',
  date_from: dateFrom, date_to: dateTo, records, daily_summaries: [{ date: FROM, currency: 'JPY', total_amount: 0, places: [{ name: null, google_maps_url: null, amount: 0 }] }], ...more,
});
const plain = (more = {}) => record('one', start + 1, { occurred_at: null, ...more });

// 形の違うもの。どれも、断る理由の文が Node 版と同じになる
const BROKEN = [
  [], null, 'x', 5, {}, wrap('x'), wrap({}), wrap([null, 5]), wrap([], FROM, TO, { schema_version: '1' }), wrap([], FROM, TO, { llm_relay_scope: 'diary_and_spending_advice' }), wrap([], FROM, TO, { daily_summaries: undefined }),
  wrap([], FROM, TO, { daily_summaries: [{ date: '2026-02-30', currency: 'ab', total_amount: -1, places: [{ name: 5, google_maps_url: 'ftp://x', amount: 0.5 }, null] }] }),
  ...[
    { id: '' }, { id: [] }, { llm_relay_scope: 'diary_and_spending_advice' }, { retention_scope: null }, { source_kind: 'cash' }, { source_kind: 5 }, { date: '2026/01/02' }, { date: '2026-13-01' }, { date: 5 }, { date: undefined },
    { occurred_at: '2026-01-02' }, { occurred_at: '2026-01-02T03:04:05+09:00' }, { occurred_at: '2026-01-02T24:00:00Z' }, { occurred_at: '2026-02-30T03:04:05Z' }, { occurred_at: '2026-01-02T03:04:05.Z' }, { occurred_at: undefined },
    { amount: 0 }, { amount: -5.5 }, { amount: '100' }, { amount: 1e300 }, { amount: -1e300 }, { amount: null }, { currency: '円' }, { currency: '円円円' }, { currency: '1234567890' }, { currency: [] }, { currency: ['a', 'b', 'c'] }, { currency: Array(9).fill(0) }, { currency: {} },
    { place: null }, { place: [] }, { place: { name: 5, google_place_id: false, google_maps_url: 'x', location: { latitude: 91, longitude: -181, accuracy_m: -1 } } }, { place: { name: null, google_place_id: null, google_maps_url: 'javascript:1', location: 5 } }, { place: {} },
    { payment: { kind: 'card', label: 5 } }, { items: {} }, { items: [{ name: '', price: 1.5, quantity: 0, category: 'x' }, 5] }, { purchase_category: null }, { expense: { planned: 'yes', rate: 1.5, rule_id: 0 } }, { expense: { planned: null, rate: -0.1, rule_id: 1.5 } },
    { source_refs: { transaction_id: 5, receipt_ids: ['a', 5, null] } }, { source_refs: { transaction_id: null, receipt_ids: 'x' } }, { source_updated_at: null }, { source_updated_at: '9999-12-31T23:59:59.123456Z' }, { privacy_class: 'x' },
  ].map((more) => wrap([plain(more)])),
];
const brokenDay = (index) => isoDay(Date.parse('2024-01-01T00:00:00Z') + index * DAY_MS);

const ANSWERS = {
  [FROM]: () => wrap(RECORDS),
  '2026-05-01': () => wrap(RECORDS.filter((one) => one.date >= '2026-05-01').slice(3).map((one) => ({ ...one, amount: one.amount + 1 })), '2026-05-01'),
  '2025-01-01': () => wrap([], '2025-01-02', '2025-01-01'),
  '2025-02-01': () => wrap([], '2025-02-01', '2025-02-01'),
};
BROKEN.forEach((body, index) => { ANSWERS[brokenDay(index)] = () => body; });
const RAW = {
  '2025-03-01': (res) => res.writeHead(500, { 'content-type': 'text/plain' }).end('だめ'.repeat(200)),
  '2025-03-02': (res) => res.writeHead(302, { location: 'http://127.0.0.1:9/x' }).end(),
  '2025-03-03': (res) => res.writeHead(200).end('<html>'),
  '2025-03-04': (res) => res.writeHead(200).end(JSON.stringify(wrap([plain({ amount: 'INF' })])).replace('"INF"', '1e999')),
};
// 部品の違いで文が変わる失敗
const vague = { rewrite: (body) => (body.includes('"error"') ? '{"error":"<理由>"}' : body) };

const LLM_REPLIES = {
  ok: (res) => res.writeHead(200, { 'content-type': 'application/json' }).end(JSON.stringify({ choices: [{ message: { content: '\n ## 傾向\n- 食費\n　' } }] })),
  fail: (res) => res.writeHead(503).end('依頼文の写し'),
  empty: (res) => res.end(JSON.stringify({ choices: [{ message: { content: '  ' } }] })),
  none: (res) => res.end('{}'),
  number: (res) => res.end(JSON.stringify({ choices: [{ message: { content: 5 } }] })),
  'null-body': (res) => res.end('null'),
  text: (res) => res.end('x'),
  moved: (res) => res.writeHead(307, { location: 'http://127.0.0.1:9/x' }).end(),
};

export async function startServices() {
  const calls = new Map();
  const server = createServer((req, res) => {
    const chunks = [];
    req.on('data', (chunk) => chunks.push(chunk));
    req.on('end', () => {
      const key = JSON.stringify([req.method, req.url, req.headers.accept, req.headers['content-type'], Buffer.concat(chunks).toString()]);
      calls.set(key, (calls.get(key) ?? 0) + 1);
      const url = new URL(req.url, 'http://x');
      const llm = url.pathname.match(/^\/llm\/(.*?)\/chat\/completions$/);
      if (llm) { LLM_REPLIES[llm[1]](res); return; }
      const day = url.searchParams.get('date_from');
      if (RAW[day]) RAW[day](res);
      else if (ANSWERS[day]) res.writeHead(200, { 'content-type': 'application/json' }).end(JSON.stringify(ANSWERS[day]()));
      else res.writeHead(404).end('no such range');
    });
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return {
    base: `http://127.0.0.1:${server.address().port}`,
    check: () => [...calls].filter(([, count]) => count % 2 !== 0).map(([key, count]) => `${key.slice(0, 3000)} が ${count} 回`),
    stop: async () => { server.closeAllConnections(); server.close(); },
  };
}

function seed(db) {
  const add = db.prepare('INSERT INTO gps_locations (user_id, device_id, recorded_at, lat, lon, accuracy_m, place_name, place_resolved_at) VALUES (?, ?, ?, ?, ?, ?, ?, 1)');
  for (const one of RECORDS) {
    const at = Date.parse(one.occurred_at ?? `${one.date}T03:00:00Z`);
    for (let count = random.int(4); count > 0; count -= 1) {
      const near = random.pick([0.0005, 0.01, 0.2]);
      const [lat, lon] = one.place.location ? [one.place.location.latitude, one.place.location.longitude] : [35.6, 139.7];
      add.run(random.pick(['me', 'me', 'me', 'other']), 'phone', new Date(at + (random.int(100) - 50) * 60_000).toISOString(), lat + (random.next() - 0.5) * near, lon + (random.next() - 0.5) * near, 10, random.pick([null, '', '駅前']));
    }
  }
  add.run('me', 'phone', '読めない時刻', 35, 139, 10, null);
}

const list = (query = '') => ({ path: `/api/spending-logs${query}` });
const insight = (kind, query = '') => ({ path: `/api/spending-logs/${kind}${query}` });
const sync = (body, more = {}) => ({ method: 'POST', path: '/api/spending-logs/sync', body, ...more });
const settings = (body) => ({ method: 'PUT', path: '/api/spending-logs/advice/settings', body });
const advise = (body, more = {}) => ({ method: 'POST', path: '/api/spending-logs/advice', body, ...more });
const all = `?date_from=${FROM}&date_to=${TO}`;
const RANGES = ['', '?date_from=2026-13-01', '?date_from=x&date_to=2026-02-30', '?date_from=', '?date_from=2026-02-02&date_to=2026-02-01', '?date_from=2020-01-01&date_to=2026-01-01', '?date_from=2025-01-01&date_to=2026-01-02',
  '?date_from=2025-01-01&date_to=2026-01-03', '?date_from=2026-02-01&date_from=2026-03-01&date_to=2026-03-02', '?date_from=0000-02-29&date_to=0000-03-01'];

const requestsFor = (base) => [
  list(), insight('stays'), insight('analytics'), insight('analytics', '?currency=USD'), { ...insight('advice') }, insight('advice/settings'), advise({}),
  sync({ date_from: FROM, date_to: TO }), list(), list(all), list(`?date_from=2026-05-01&source_kind=receipt`), list('?source_kind=transaction&date_to=2026-02-01'), list('?source_kind=x'), list('?date_from=2026-02-02&date_to=2026-02-01'), list('?date_from=2026-02-02x&source_kind='),
  ...RANGES.flatMap((query) => [insight('stays', query), insight('analytics', query)]),
  insight('stays', all), insight('analytics', all), ...['USD', 'usd', 'EUR', 'JPY', 'GBP', 'ab', '123456789', '円円円'].map((currency) => insight('analytics', `${all}&currency=${encodeURIComponent(currency)}`)),
  insight('analytics', '?date_from=2026-02-01&date_to=2026-03-31'), insight('analytics', '?date_from=2026-03-01&date_to=2026-03-01'),

  advise({ date_from: FROM, date_to: TO }), ...[null, [], 'x', '{', { consent: 'yes', base_url: '', model: 5 }, { base_url: 'x' }, { base_url: 'ftp://127.0.0.1' }, { base_url: 'http://example.test/v1' }, { base_url: 'http://localhost.evil.test' }, { base_url: 'http://127.0.0.1.evil.test' },
    { base_url: 'http://10.0.0.1' }, { base_url: 'http://[::1]:1/v1' }, { base_url: 'http://127.1:5/' }, { base_url: 'http://LOCALHOST:5' }, { model: ' ' }].map(settings),
  settings({ consent: true, unknown: 1 }), list(`${all}&source_kind=receipt`), advise({ date_from: FROM, date_to: TO }), settings({ base_url: `${base}/llm/ok`, model: 'm"1' }),
  advise({ date_from: FROM, date_to: TO }), advise({ date_from: FROM, date_to: TO, currency: 'USD' }), advise({ date_from: FROM, date_to: TO, currency: 'EUR' }), advise({ date_from: '2026-03-01', date_to: '2026-03-31' }), advise({ date_from: FROM, date_to: TO, currency: 'GBP' }), advise({ date_from: '2020-01-01', date_to: '2020-01-02' }),
  advise({ date_from: 5, currency: null }), advise({ date_from: '2026-02-02', date_to: '2026-02-01' }), advise('{'), advise('[]'), insight('advice'),
  ...Object.keys(LLM_REPLIES).filter((name) => name !== 'ok').flatMap((name) => [settings({ base_url: `${base}/llm/${name}/?x#y` }), advise({ date_from: FROM, date_to: TO }, ['text', 'moved'].includes(name) ? vague : {})]),
  settings({ base_url: 'http://127.0.0.1:9' }), advise({ date_from: FROM, date_to: TO }, vague),

  // 同意したまま取り込むと、広い範囲で入る。取り消すと、全部の行が戻る
  sync({ date_from: '2026-05-01', date_to: TO }), list('?date_from=2026-04-25'), settings({ consent: false }), settings({ consent: false }), list('?date_from=2026-06-01'), insight('advice/settings'),
  sync({ date_from: '2025-01-01', date_to: '2025-01-01' }), sync({ date_from: '2025-02-01', date_to: '2025-02-01' }), sync({ date_from: '2025-03-01', date_to: '2025-03-01' }), sync({ date_from: '2025-03-02', date_to: '2025-03-02' }, vague),
  sync({ date_from: '2025-03-03', date_to: '2025-03-03' }, vague), sync({ date_from: '2025-03-04', date_to: '2025-03-04' }), sync({ date_from: '2025-04-01', date_to: '2025-04-01' }), sync({ date_from: '2025-04-02', date_to: '2025-04-01' }), sync('{'), sync('null'), sync('[1]'), sync({ date_from: 5, date_to: null }), sync('', { note: '空の本文' }),
  ...BROKEN.map((_, index) => sync({ date_from: brokenDay(index), date_to: brokenDay(index) })),
  { ...list(), headers: { origin: 'https://evil.test' } }, { ...sync({}), headers: { host: 'evil.test' } }, { method: 'DELETE', path: '/api/spending-logs' }, list('/x'),
];

const scenario = (env) => async () => {
  const services = await startServices();
  return { requests: env ? [sync({ date_from: FROM, date_to: TO })] : requestsFor(services.base), env: env ?? { QUAESTOR_URL: `${services.base}/ignored?x` }, check: services.check, stop: services.stop };
};

export { seed };
export const setup = scenario();
export const variants = [
  { ...inUtc({ seed }), setup: scenario() },
  ...Object.entries({ none: {}, empty: { QUAESTOR_URL: '' }, 'odd-url': { QUAESTOR_URL: 'x' }, file: { QUAESTOR_URL: 'file:///etc' }, remote: { QUAESTOR_URL: 'http://198.51.100.7:1' } }).map(([name, env]) => ({ name, setup: scenario(env) })),
  // 手で直されて形の違ってしまった行
  { name: 'odd-rows', setup: async () => ({ requests: [list(), insight('stays'), insight('analytics', '?currency=JPY'), advise({})], stop: async () => {} }), seed: (db) => {
    db.prepare(`INSERT INTO sensitive_spending_logs (id, privacy_class, retention_scope, llm_relay_scope, source_service, source_kind, occurred_on, amount, currency, payment_json, items_json, purchase_category, source_refs_json, source_updated_at, synced_at)
      VALUES ('x', 'sensitive.financial_location', 'local_only', 'diary_and_spending_advice', 'quaestor', 'receipt', ?, 120, 'JPY', '{"kind":"x"}', '[]', 'food', '{}', 'x', 'x')`).run(isoDay(Date.now() - DAY_MS));
    db.prepare("INSERT INTO app_settings (key, value) VALUES ('spending_advice.consent', '1')").run();
  } },
];
