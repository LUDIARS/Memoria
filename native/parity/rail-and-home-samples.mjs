// 運行情報のページ (書いたものと、部品を並べ替え・壊して作ったもの) と、自宅のまわりを歩いた跡
import { makeRandom } from './lib/samples.mjs';

const LABEL = '<div class="labelLarge"><h1>運行情報 関東</h1><span>9月24日 13時24分更新</span></div>';
const row = (id, { name = `路線${id}`, status = '平常運転', detail = '案内', path = `/diainfo/${id}/0`, more = '' } = {}) => `<tr><td><a href="${path}">${name}</a></td><td>${status}</td><td>${detail}</td>${more}</tr>`;
const company = (name, rows) => `<div class="labelSmall"><h3>${name}</h3></div><div class="elmTblLstLine"><table><tr><th>路線</th><th>状況</th><th>詳細</th></tr>${rows.join('')}</table></div>`;

/** 事業者 count 社 × 10 路線。change(行の並び, 何社目) で中身を変える */
export function railPage({ label = LABEL, count = 10, change = (rows) => rows, body = (area) => area } = {}) {
  const groups = Array.from({ length: count }, (_, group) => company(`事業者${group}`, change(Array.from({ length: 10 }, (_, i) => row(group * 10 + i + 1)), group)));
  return `<!doctype html><html><body><div id="main">${label}<div id="mdStatusTroubleLine"><table>${row(1)}</table></div><div id="mdAreaMajorLine">${body(groups.join('\n'))}</div></div></body></html>`;
}
const first = (make) => ({ change: (rows, group) => (group === 0 ? make(rows) : rows) });
const labelled = (text) => ({ label: LABEL.replace('9月24日 13時24分更新', text) });

const written = [
  {}, { count: 12 }, { count: 9 }, first((rows) => rows.slice(1)), first((rows) => [...rows, rows[0]]), first((rows) => [...rows, row(1, { name: '別の路線' })]), first((rows) => [...rows, row(11)]), first(() => []),
  first((rows) => [row(1, { status: '<span class="icnAlert">[!]</span> 運転見合わせ', detail: '&lt;A&gt; &amp; B&nbsp;の<br>影響　' }), ...rows.slice(1)]), first((rows) => [row(1, { status: '' }), ...rows.slice(1)]), first((rows) => [row(1, { name: ' ' }), ...rows.slice(1)]),
  first((rows) => [row(1, { detail: '　' }), ...rows.slice(1)]), first((rows) => [row(1, { more: '<td>余り</td>' }), ...rows.slice(1)]),
  ...['/diainfo/43/44', '/diainfo/1/0?x', '/diainfo/1', 'https://transit.yahoo.co.jp/diainfo/1/0', '/diainfo/１/0', ' /diainfo/1/0', '/diainfo/1/0\n', '', '/diainfo//0', '/diainfo/&#49;/0'].map((path) => first((rows) => [row(1, { path }), ...rows.slice(1)])),
  ...['12月3日1時2分更新', '123月4日 5時6分更新', '1月2日\n　3時4分更新 5月6日 7時8分更新', '1月2日 345時6分更新', '1月2日 3時4分', '', '更新', '月日時分更新', '１月2日 3時4分更新', '1月2日 3時4分更新中'].map(labelled),
  { label: LABEL.replace('関東', '近畿') }, { label: LABEL.replace('labelLarge', 'labelLarge2') }, { label: LABEL.replace('labelLarge', 'a labelLarge b') }, { label: `<h1>x</h1>${LABEL}` },
  { body: (area) => area.replace('<h3>事業者0</h3>', '') }, { body: (area) => area.replace('事業者3', '') }, { body: (area) => `${area}<div><h3>終わり</h3></div>` }, { body: (area) => `<table>${row(500)}</table>${area}` }, { body: (area) => `文字${area}<!-- <h3>x</h3> -->` },
  { body: (area) => `<div>${area}</div>` }, { body: (area) => area.replace('</table>', '') }, { body: (area) => area.replaceAll('</td>', '') }, { body: (area) => area.toUpperCase() }, { body: (area) => area.replace('<h3>事業者1</h3>', '<h3>甲</h3><h3>乙</h3>') },
].map(railPage);

const random = makeRandom(824);
const PARTS = ['</table>', '<table>', '</div>', '<div>', '<h3>新しい社</h3>', '<tr>', '</tr>', '<td>', '</td>', row(3), row(300), row(301, { status: '遅延' }), '<a href="/diainfo/9/0">', '</a>', '文字', '<br>', '<!--', '-->', '<p>', '<script>x</script>'];
/** 行の境目に部品を足すか、どこかを短く切り取る */
function broken() {
  let html = railPage({ count: 11 });
  for (let i = 0; i < 1 + random.int(2); i += 1) {
    const at = html.indexOf(random.pick(['<tr>', '<div', '</table>', '<h3>']), 300 + random.int(html.length - 300));
    if (at < 0) continue;
    html = random.int(2) ? html.slice(0, at) + random.pick(PARTS) + html.slice(at) : html.slice(0, at) + html.slice(at + 1 + random.int(40));
  }
  return html;
}
export const railPages = [...written, '', '<h1>ログイン</h1>', '<h1>関東</h1>', ...Array.from({ length: 600 }, broken)];

const MINUTE_MS = 60_000;
const START = Date.parse('2026-10-13T10:00:00Z');
const CONFIGS = [{ enabled: true }, { enabled: true, nearRadiusM: 300, hysteresisM: 0, cooldownMin: 0 }, { enabled: true, hysteresisM: 300, cooldownMin: 180, staleMin: 1 }, { enabled: true, nearRadiusM: '5000', cooldownMin: 3 }, { enabled: 'true' }, { enabled: true, nearRadiusM: null, staleMin: 'x' }];
/** 家のまわりを行き来する。位置は遅れて届いたり、精度が悪かったり、来なかったりする */
function walk(_, index) {
  let now = START;
  let meters = random.int(400);
  const steps = Array.from({ length: 60 }, () => {
    now += random.pick([MINUTE_MS, MINUTE_MS, MINUTE_MS, 5 * MINUTE_MS, 20 * MINUTE_MS]);
    meters = Math.max(0, meters + random.pick([0, 20, -20, 60, -60, 300, -300, 1500, -1500, 6000, -6000]));
    return { now, at: now - random.pick([0, 0, 0, 30_000, MINUTE_MS, 15 * MINUTE_MS, 16 * MINUTE_MS, -MINUTE_MS]), lat: 35 + meters / 111_194.9, accuracy: random.pick([null, 5, 5, 5, 300, 301, 2000]) };
  });
  return { config: CONFIGS[index % CONFIGS.length], radius: [150, null, 0, 90, 1200][index % 5], steps };
}
export const homeWalks = Array.from({ length: 300 }, walk);
