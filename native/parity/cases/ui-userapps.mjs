// 画面: ユーザーアプリ > 通信の記録・ふるさと納税
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

import { replyMark, saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';
import { both, fixRow as fixScreenRow, open } from '../lib/screens.mjs';
import { writeAdapters } from '../packet-samples.mjs';

const [PACKETS, GIFTS] = ['/ui/userapps/packets', '/ui/userapps/furusato'];
const press = { x: '1' };
const HERE = '192.0.2.10';
const query = (values) => new URLSearchParams(values).toString();

/** 出ていくもの・入ってくるもの・この PC の中のもの・番地しか分からないもの・たくさんの相手 */
function writeLogs(root) {
  const now = Date.now() / 1000;
  const line = (at, from, to, name = '', port = '443') => [at, 'TLSv1.3', from, to, '50000', port, '', '', name, '', ''].join('\t');
  const many = Array.from({ length: 60 }, (_, i) => line(now - 7200, HERE, `198.51.100.${i + 1}`, `host-${i}.test`));
  const ports = Array.from({ length: 40 }, (_, i) => line(now - 60, HERE, '203.0.113.9', 'ports.test', String(1000 + i)));
  const lines = [...many, ...ports, ...Array(90).fill(line(now - 60, HERE, '203.0.113.5', 'api.anthropic.com')), ...Array(80).fill(line(now - 60, HERE, '203.0.113.6', 'a<b>&"c".test')), line(now - 60, HERE, '127.0.0.1'), line(now - 60, '203.0.113.7', HERE), line(now - 60, HERE, '203.0.113.8', 'frames.test'), line(now - 60, HERE, '203.0.113.8', 'fails.test')];
  return writeAdapters(root, [
    { dir: 'wifi', meta: { Friendly: 'Wi-Fi <b>', Alias: '別名', Index: 3, LocalIps: [HERE] }, raw: `見出し\n${lines.join('\n')}\n` }, { dir: 'cable', meta: { Friendly: '有線', Alias: 'x', Index: 5, LocalIps: ['192.0.2.11'] }, raw: `見出し\n${line(now - 60, '192.0.2.11', '203.0.113.20', 'cable.test')}\n` },
  ]);
}

const at = (values) => `${PACKETS}?${query(values)}`;
const ODD = 'a<b>&"c".test';
const register = (key, note, screen) => both('POST', '/api/packet-monitor/registered', { key, note }, { path: `${PACKETS}/register`, form: { key, note: ` ${note} ` }, from: at({ open: key }), shows: ['を登録しました'], ...screen });
const unregister = (key, screen) => both('DELETE', `/api/packet-monitor/registered/${encodeURIComponent(encodeURIComponent(key))}`, undefined, { path: `${PACKETS}/unregister`, form: { key }, from: at({ open: key }), shows: ['登録を外しました'], ...screen });
const ask = (kind, path, body, screen) => both('POST', `/api/packet-monitor/${kind}`, body, { path: `${PACKETS}/${path}`, form: { question: JSON.stringify(body) }, ...screen });
const target = (reply) => `宛先 ${replyMark(reply)}`;
const inspect = (body, screen) => both('POST', '/api/packet-monitor/inspect', body, { path: `${PACKETS}/inspect`, form: Object.fromEntries(Object.entries(body).map(([key, value]) => [key, String(value)])), ...screen });
const packets = [
  open('/ui/userapps', { shows: ['class="sub-tab active" href="/ui/userapps/packets"'] }), open(PACKETS, { shows: ['Wi-Fi &lt;b&gt; (出 ', '有線 (出 1・入 0)', 'Anthropic', 'a&lt;b&gt;&amp;&quot;c&quot;.test', 'サービス不明', '50 / 66 件表示中', 'id="packet-rows-more"', 'offset=50'], hides: ['<b>&"c"', 'id="packets" class="panel" data-refresh="10"', 'cable.test'] }),
  open(at({ offset: '50' }), { shows: ['host-', 'この PC と回線の中'], hides: ['もっと表示'] }), open(at({ q: 'ANTHROPIC' }), { shows: ['api.anthropic.com', '1 / 1 件表示中'], hides: ['host-1.test'] }), open(at({ q: '198.51.100.7' }), { shows: ['host-6.test'] }), open(at({ q: 'zzz' }), { shows: ['当てはまる相手はありません'] }), open(at({ only: 'unnamed' }), { shows: ['host-1.test'], hides: ['open=api.anthropic.com', 'この PC と回線の中'] }),
  open(at({ minutes: '5' }), { shows: ['ports.test'], hides: ['host-1.test'] }), open(at({ adapter: '5' }), { shows: ['cable.test', 'value="5" selected'] }), open(at({ adapter: 'x' }), { shows: ['value="3" selected'] }), open(at({ view: 'in' }), { shows: ['203.0.113.7'], hides: ['ports.test'] }), open(at({ live: '1' }), { shows: ['見続けています', 'id="packets" class="panel" data-refresh="10"', 'name="live" value="1"'] }),
  open(at({ open: 'ports.test' }), { shows: ['30 / 40 件表示中', 'flows=30', '何の相手か聞く', '&quot;target&quot;:&quot;ports.test&quot;', '<option>203.0.113.9</option>', 'packet-row active'] }), open(at({ open: 'ports.test', flows: '30' }), { shows: ['<td>1039</td>'], hides: ['<td>1000</td>'] }), open(at({ open: '無い' }), { shows: ['class="detail" hidden'] }),
  register(ODD, 'メモ <i>', { shows: ['を登録しました', '✓ 登録済み', 'の登録を外しますか？'] }), register('100% の宛先', ''), register('', '', { status: 400, shows: ['id="failure"'] }), open(at({ only: 'new' }), { shows: ['ports.test'], hides: ['&quot;c&quot;.test'] }), open('/ui/database/endpoints', { shows: ['メモ &lt;i&gt;'] }), unregister(ODD, { shows: ['登録を外しました', '知っている相手として登録'] }), unregister('100% の宛先'), { path: '/api/packet-monitor/registered' },
  ask('identify-with-ai', 'identify', { target: target({ name: 'サービス <b>', confidence: 0.85, reasoning: '名前から & 推定' }), remotes: [{ proto: 'TCP', remote_ip: '1.2.3.4', remote_port: '443', count: 5 }], hint: 'x.test', ptr: '', processes: ['a.exe'] }, { shows: ['サービス &lt;b&gt;', '確かさ 85%', '名前から &amp; 推定', 'この名前で登録'] }),
  ask('identify-with-ai', 'identify', { target: target('だめ') }, { shows: ['分かりませんでした', '確かさ 0%'], hides: ['この名前で登録'] }), ask('identify-with-ai', 'identify', {}, { status: 400 }), open(`${PACKETS}/identify`, { form: { question: '{' }, status: 400, shows: ['聞くことが読めません'] }),
  ask('identify-process', 'identify-process', { process: target({ vendor: '会社', product: '製品 <b>', category: 'dev-tool', description: '説明', expected_behavior: 'HTTPS', confidence: 0.5 }), pids: [1], paths: ['C:\\a.exe'], outbound: [], inbound: [] }, { shows: ['製品 &lt;b&gt;', '開発の道具', '会社', 'HTTPS'] }),
  inspect({ target: 'frames.test', adapter_index: 3, max_packets: 5, max_seconds: 2 }, { shows: ['id="packet-inside"', '3 個のパケット', '中身 1'] }), inspect({ target: 'frames.test', adapter_index: 3 }, { shows: ['(前に取ったもの)'] }), inspect({ target: 'fails.test', adapter_index: 3 }, { shows: ['class="failure"', '権限がありません'] }), inspect({ target: 'a b', adapter_index: 3 }, { status: 400 }),
  open(at({ view: 'apps' }), { shows: ['直近 5 分', 'name="view" value="apps"', 'この期間の接続はありません'] }), open(at({ view: 'apps', minutes: '360', open: 'x' }), { shows: ['value="5" selected'] }),
];

const YEAR = new Date().getFullYear();
const API = '/plugins/furusato-nozei/api';
const GIFT = { year: YEAR, municipality: '見本市 <b>', product_name: '米 "10kg"', category: null, amount_yen: 14_000, donated_at: '2026-02-03', expected_ship_start: null, expected_ship_end: null };
const EMPTY = { year: '', municipality: '', product_name: '', category: '', amount_yen: '', donated_at: '', expected_ship_start: '', expected_ship_end: '' };
const add = (sent, form, screen) => both('POST', `${API}/gifts`, { ...GIFT, ...sent }, { path: `${GIFTS}/gifts/add`, form: { ...EMPTY, municipality: ' 見本市 <b> ', product_name: '米 "10kg"', amount_yen: '14000', donated_at: '2026-02-03', ...form }, from: GIFTS, shows: ['を記録しました'], ...screen });
const refused = (form) => open(`${GIFTS}/gifts/add`, { form: { ...EMPTY, ...form }, status: 400, shows: ['自治体・返礼品の名前・寄付した額を入れてください'] });
const gift = (method, id, body, action, form, screen) => both(method, `${API}/gifts/${id}`, body, { path: `${GIFTS}/gifts/${id}/${action}`, form: { ...press, ...form }, from: GIFTS, ...screen });
const wish = (method, id, body, action, form, screen) => both(method, `${API}/bookmarks/${id}`, body, { path: `${GIFTS}/wishes/${id}/${action}`, form: { ...press, ...form }, from: `${GIFTS}?view=wishes`, ...screen });
const bookmark = (n, more) => ({ method: 'POST', path: `${API}/bookmarks`, body: { url: `https://furusato.test/${n}`, product_name: `品 ${n}`, ...more }, intendedHeaders: (headers) => ({ 'cache-control': 'no-store', ...headers }) });
const income = (sent, form, screen) => both('POST', `${API}/settings`, { annual_income_yen: 0, marital_status: 'single', dependents_general: 0, dependents_specific: 0, social_insurance_rate: 0.15, other_deductions_yen: 0, ...sent },
  { path: `${GIFTS}/income`, form: { annual_income_yen: '', marital_status: 'single', dependents_general: '', dependents_specific: '', social_insurance_rate: '', other_deductions_yen: '', ...form }, from: `${GIFTS}?view=income`, shows: ['控除の上限は、おおよそ'], ...screen });
const suggest = (year, screen) => both('POST', `${API}/suggest`, { year }, { path: `${GIFTS}/advice`, form: { year: String(year) }, from: `${GIFTS}?view=advice`, ...screen });
const gifts = [
  { ...both('GET', `${API}/summary`, undefined, { path: GIFTS, shows: ['控除の上限', '年の記録はまだありません', `value="${YEAR}" selected`, '返礼品を記録'] }) },
  income({ annual_income_yen: 6_000_000, marital_status: 'spouse_deduction', dependents_general: 1, dependents_specific: 2, social_insurance_rate: 0.14, other_deductions_yen: 10_000 }, { annual_income_yen: '6000000', marital_status: 'spouse_deduction', dependents_general: '1', dependents_specific: '2', social_insurance_rate: '0.14', other_deductions_yen: '10000' }, { shows: ['おおよそ', '円 です', 'value="6000000"', 'value="spouse_deduction" selected', 'value="0.14"', 'この金額は概算です'] }), income({}, {}), income({ annual_income_yen: 6_000_000 }, { annual_income_yen: '6000000' }),
  add({}, { year: String(YEAR) }, { shows: ['を記録しました', '見本市 &lt;b&gt;', '米 &quot;10kg&quot;', '14,000 円', '2026-02-03 に寄付'] }), add({ category: '肉', expected_ship_start: '2099-01-01', expected_ship_end: '2099-02-01', amount_yen: 20_000 }, { category: ' 肉 ', expected_ship_start: '2099-01-01', expected_ship_end: '2099-02-01', amount_yen: '20000' }, { shows: ['まだ届いていない', '発送の予定 2099-01-01 〜 2099-02-01', '34,000 円', '記録した寄付の移り変わり'] }),
  add({ year: 2024, donated_at: null }, { year: '2024', donated_at: '' }), refused({}), refused({ municipality: 'a', product_name: 'b', amount_yen: '0' }), refused({ municipality: 'a', product_name: ' ', amount_yen: '5' }), open(`${GIFTS}?year=2024`, { shows: ['2024 年に寄付した額', 'value="2024" selected', '見本市'] }), open(`${GIFTS}?year=1999`, { shows: ['1999 年の記録はまだありません'] }), open(`${GIFTS}?year=x&view=x`, { shows: [`value="${YEAR}" selected`] }),
  gift('PATCH', 2, { arrived_at: new Date().toLocaleDateString('en-CA') }, 'arrived', { arrived: '1' }, { shows: ['✓ 届いた', '届いたのを取り消す'] }), gift('PATCH', 2, { arrived_at: null }, 'arrived', { arrived: '' }, { shows: ['印を外しました'] }), gift('PATCH', 99, { arrived_at: null }, 'arrived', { arrived: '' }, { status: 404 }),
  open(`${GIFTS}/gifts/1/delete`, { form: { confirm: '「米」の記録を削除しますか？' }, shows: ['の記録を削除しますか？'] }), gift('DELETE', 1, undefined, 'delete', {}, { shows: ['削除しました', '20,000 円'] }),
  bookmark(1, { municipality: '町 <i>', amount_yen: 9000 }), bookmark(2, { url: 'javascript:alert(1)' }), bookmark(3), bookmark(4), open(`${GIFTS}?view=wishes`, { shows: ['href="https://furusato.test/1"', '町 &lt;i&gt;', '自治体は不明', 'value="9000"', '見ている', '<span>品 2</span>'], hides: ['href="javascript'] }),
  wish('PATCH', 1, { status: 'donated', amount_yen: 9500, year: YEAR }, 'donated', { amount_yen: '9500' }, { shows: ['返礼品に移しました', '寄付した', '29,500 円'] }), open(`${GIFTS}/wishes/3/donated`, { form: { amount_yen: '' }, status: 400, shows: ['寄付した額を入れてください'] }), wish('PATCH', 3, { status: 'dismissed' }, 'dismiss', {}, { shows: ['見送り'] }), wish('PATCH', 99, { status: 'dismissed' }, 'dismiss', {}, { status: 404 }), wish('DELETE', 4, undefined, 'delete', {}, { hides: ['品 4'] }),
  ...Array.from({ length: 55 }, (_, i) => bookmark(100 + i)), open(`${GIFTS}?view=wishes`, { shows: ['50 / 58 件表示中', 'offset=50'] }), open(`${GIFTS}?view=wishes&offset=50`, { hides: ['もっと表示'] }),
  open(`${GIFTS}?view=advice`, { shows: ['まだ提案はありません'] }), bookmark(900, { product_name: `印 ${replyMark('## 提案\n\n- **米** <b>\n- [x](javascript:1)')}` }), suggest(YEAR, { shows: ['提案ができました', '<b>米</b> &lt;b&gt;'], hides: ['href="javascript'] }),
  ...['', '/'].map((path) => open(`/plugins/furusato-nozei${path}`, { shows: ['id="gift-summary"'] })),
];

// C++ 版は、気になる品を寄付にしたときも傾向へ残す
export const fixRow = (table, row) => (table === 'plugin_trends' && row.series === 'furusato_donation_yen' && row.value === 9500 ? null : fixScreenRow(table, row));
export async function setup() {
  const llm = await startFakeApi();
  const logs = writeLogs(mkdtempSync(join(tmpdir(), 'memoria-ui-packets-')));
  return {
    requests: [...packets, ...gifts], check: () => llm.unpaired(), stop: () => { llm.close(); rmSync(logs, { recursive: true, force: true }); },
    env: { MEMORIA_PACKETMON_LOG_ROOT: logs, MEMORIA_TSHARK_BIN: fileURLToPath(new URL('../fixtures/bin/fake-tshark.sh', import.meta.url)) },
    seed: (db, dir) => {
      saveSettings(db, { 'llm.endpoint_identify.provider': 'gamma', 'llm.plugin_llm.provider': 'gamma', 'llm.gamma.base_url': `${llm.base}/scripted/v1` });
      writeFileSync(join(dir, 'packet-monitor-registered.json'), '[]');
    },
  };
}
export const variants = [{ name: 'no-logs', env: { MEMORIA_PACKETMON_LOG_ROOT: '/nonexistent/logs', HOME: '/nonexistent' }, requests: [open(PACKETS, { shows: ['まだ通信の記録がありません', 'ディレクトリが見つかりません', 'open=packetmon'] })] }];
