// 画面: ログ > レシート・クレカ・消費傾向。Quaestor と手元の LLM は偽物
import { saveSettings } from '../lib/fake-llm-api.mjs';
import { both, fixRow, open } from '../lib/screens.mjs';
import { startServices } from './spending.mjs';

const at = (sub, query = '') => `/ui/worklog/${sub}${query}`;
const TREND = at('spending');
const DAY_MS = 86_400_000;
/** この PC の時間帯 (日本) での、今日から数えた日 */
const day = (daysAgo) => new Date(Date.now() - daysAgo * DAY_MS).toLocaleDateString('sv-SE', { timeZone: 'Asia/Tokyo' });
const post = { x: '1' };

function seed(db) {
  const add = db.prepare(`INSERT INTO sensitive_spending_logs (id, privacy_class, retention_scope, llm_relay_scope, source_service, source_kind, occurred_on, occurred_at, amount, currency, place_name, google_maps_url, latitude, longitude, payment_json, items_json, purchase_category, source_refs_json, source_updated_at, synced_at)
    VALUES (@id, 'sensitive.financial_location', 'local_only', 'diary_only', 'quaestor', @kind, @on, @at, @amount, @currency, @place, @map, @lat, @lon, @payment, @items, @category, '{"transaction_id":null,"receipt_ids":[]}', '2026-01-01T00:00:00Z', '2026-01-01T00:00:00Z')`);
  const row = (id, more) => add.run({ id, kind: 'receipt', on: '2026-03-05', at: null, amount: 1200, currency: 'JPY', place: '店', map: null, lat: null, lon: null, payment: '{"kind":"cash","label":null}', items: '[]', category: 'food', ...more });
  row('a', { place: '店 <b>', at: '2026-03-05T03:04:05Z', map: 'https://maps.test/?q=1&z=2', lat: 35.5, lon: 139.5, items: JSON.stringify([{ name: '品 <i>', price: 300, quantity: 1.5, category: 'food' }, { name: '値引き', price: -20, quantity: null, category: 'food' }]) });
  row('b', { place: null, amount: 5, currency: 'USD', category: 'undetermined', payment: '{"kind":"credit_card","label":"カード & A"}' });
  row('c', { kind: 'transaction', at: '2026-03-05T04:00:00Z', lat: 10, lon: 10, amount: 1_234_567, items: '[{"name":"明細の品","price":1,"quantity":null,"category":"food"}]' });
  db.prepare("INSERT INTO gps_locations (user_id, device_id, recorded_at, lat, lon, place_resolved_at) VALUES ('me', 'd', ?, 35.5, 139.5, 1)").run('2026-03-05T03:05:00.000Z');
  db.prepare("INSERT INTO gps_locations (user_id, device_id, recorded_at, lat, lon, place_resolved_at) VALUES ('me', 'd', ?, 35.5, 139.5, 1)").run('2026-03-05T04:01:00.000Z');
  for (const [index, ago] of [2, 28, 3, 4, 5].entries()) row(`t${index}`, { on: day(ago), place: index < 2 ? '定期 <b>' : '', amount: index < 2 ? 980 : 100 });
  row('big', { on: day(1), place: '大きい買い物', amount: 90_000 }); row('usd', { on: day(1), currency: 'USD', amount: 7, category: 'toy' });
  const report = db.prepare("INSERT INTO spending_advice_reports (date_from, date_to, currency, provider_label, model, analytics_json, advice_markdown, record_count, generated_at) VALUES (?, ?, ?, 'LLM <b>', 'm', '{}', ?, 1, '2026-03-05T00:00:00.000Z')");
  report.run('2026-01-01', '2026-01-31', 'JPY', '## 見出し\n- <script>x</script> **太字**'); report.run(day(29), day(0), 'USD', 'ドルの助言');
}

const fetched = (form, body, screen) => both('POST', '/api/spending-logs/sync', body, { path: `${TREND}/fetch`, form: { from: '', to: '', ...form }, ...screen });
const consent = (isGiven, screen) => both('PUT', '/api/spending-logs/advice/settings', { consent: isGiven }, { path: `${TREND}/consent`, form: { consent: isGiven ? '1' : '' }, ...screen });
const address = (base_url) => ({ method: 'PUT', path: '/api/spending-logs/advice/settings', body: { base_url } });
const advice = (currency, screen) => both('POST', '/api/spending-logs/advice', { currency }, { path: `${TREND}/advice`, form: { currency }, ...screen });

export async function setup() {
  const services = await startServices();
  const requests = [
    open(at('receipt', '?date=2026-03-05'), { shows: ['2 件 · 合計 1,200 JPY / 5 USD', '店 &lt;b&gt;', '12:04', '--:--', 'https://maps.test/?q=1&amp;z=2', '品 &lt;i&gt;', '300 JPY ×1.5', '-20 JPY', '現金 · 食費', '📍 その時刻にそこにいた', 'この店の名前を滞在に使えます', '(店名不明)', 'カード &amp; A · 未分類'], hides: ['1,234,567'] }),
    open(at('card', '?date=2026-03-05'), { shows: ['1 件 · 合計 1,234,567 JPY', '⚠ 別の場所にいた'], hides: ['明細の品'] }), open(at('receipt', '?date=2025-01-01'), { shows: ['この日のレシートはありません', 'Quaestor から取り込めます'] }), open(at('card', '?date=2025-01-01'), { shows: ['明細はありません'] }),
    open(TREND, { shows: ['<option value="JPY" selected>', '<option value="USD"', '分類ごと', '食費', '定期 &lt;b&gt;', '大きい買い物', '90,000 JPY', '月ごと', '別の期間についての助言', 'LLM &lt;b&gt;', '&lt;script&gt;', '<b>太字</b>', '同意すると'], hides: ['<script>x', '助言を作る</button>', 'ドルの助言'] }),
    open(`${TREND}?currency=USD`, { shows: ['<option value="USD" selected>', '趣味 / 玩具', 'ドルの助言'], hides: ['別の期間についての助言'] }), open(`${TREND}?currency=EUR`, { shows: ['<option value="JPY" selected>'] }),
    both('GET', '/api/spending-logs/analytics?currency=x', undefined, { path: `${TREND}?currency=x`, status: 400, shows: ['id="failure"'] }),
    advice('JPY', { status: 403, shows: ['id="failure"'] }), consent(true, { shows: ['同意を記録しました', '助言を作る</button>', '同意を取り消す'] }), address(`${services.base}/llm/ok`), advice('JPY', { from: `${TREND}?currency=JPY`, shows: ['助言を作りました', '傾向', '食費'], hides: ['別の期間についての助言'] }),
    address(`${services.base}/llm/fail`), advice('USD', { status: 502, shows: ['id="failure"'] }), consent(false, { shows: ['同意を取り消しました'], hides: ['助言を作る</button>'] }),
    fetched({ from: '2026-01-15', to: '2026-06-30' }, { date_from: '2026-01-15', date_to: '2026-06-30' }, { shows: ['2026-01-15 〜 2026-06-30 を取り込みました'] }), fetched({ from: '2025-02-01', to: '2025-02-01' }, { date_from: '2025-02-01', date_to: '2025-02-01' }, { shows: ['(0 件'] }),
    fetched({ from: '2025-04-02', to: '2025-04-01' }, { date_from: '2025-04-02', date_to: '2025-04-01' }, { status: 400, shows: ['id="failure"'] }), fetched({ to: '2025-04-01', from: '2025-04-01' }, { date_from: '2025-04-01', date_to: '2025-04-01' }, { status: 502, shows: ['id="failure"'] }), fetched({}, {}, { status: 502 }),
    open(`${TREND}/consent`, { form: { ...post, confirm: 'よいですか？' }, shows: ['よいですか？'] }),
  ];
  return { requests, env: { QUAESTOR_URL: services.base }, check: services.check, stop: services.stop };
}

export { fixRow, seed };
export const variants = [
  { name: 'empty', fixRow, setup: async () => ({ requests: [open(TREND, { shows: ['この期間の支出の記録はありません', 'まだ助言はありません'], hides: ['name="currency"'] }), fetched({}, {}, { status: 503, shows: ['QUAESTOR_URL'] })], env: { QUAESTOR_URL: '' }, stop: async () => {} }), seed: (db) => saveSettings(db, {}) },
];
