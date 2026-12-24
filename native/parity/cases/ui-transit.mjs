// 画面: 交通 > 検索・乗車履歴
import { both, fixRow, open } from '../lib/screens.mjs';

export { fixRow };

const [SEARCH, RIDES, API] = ['/ui/transit/search', '/ui/transit/rides', '/api/transit/rides'];
const DAY = '2026-01-05';

export function seed(db) {
  const ride = db.prepare(`INSERT INTO transit_rides (id, recorded_at, from_station, to_station, line_name, train_type, departure_at, arrival_at, duration_min, fare_yen, segments_json, notes, detected_from_gps, max_speed_kmh)
    VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)`);
  ride.run(1, `${DAY} 01:00:00`, '東京 <b>', '品川', 'JR 東海道線', '各停', `${DAY}T10:00`, `${DAY}T10:11:00+09:00`, 11, 180, JSON.stringify([{ from_station: '東京', to_station: '品川', line: '<i>線' }]), 'メモ\n2 行目', 0, null);
  ride.run(2, `${DAY} 02:00:00`, '品川', '渋谷', null, null, null, null, null, null, '壊れた', null, 1, 81.6);
  // 1 時間、毎分 1km を進んでから止まる (GPS からの検出)
  const fix = db.prepare("INSERT INTO gps_locations (user_id, recorded_at, lat, lon, place_resolved_at) VALUES ('me', ?, ?, 139.7, 1)");
  const start = Date.now() - 6 * 3_600_000;
  for (let minute = 0; minute < 60; minute += 1) fix.run(new Date(start + minute * 60_000).toISOString(), 35.5 + Math.min(minute, 30) * 0.009);
  db.exec("INSERT INTO stations (name, line, prefecture, lat, lon, is_terminal, imported_at) VALUES ('始まり', '線', '東京都', 35.5, 139.7, 0, 'x'), ('終わり', '線', '東京都', 35.77, 139.7, 0, 'x')");
}

const FORM = { from_station: '', to_station: '', line_name: '', train_type: '', departure_at: '', arrival_at: '', fare_yen: '', duration_min: '', notes: '' };
const add = (body, form, screen) => both('POST', API, body, { path: `${RIDES}/add`, form: { ...FORM, ...form }, from: `${RIDES}?open=new`, shows: ['🚆 乗車を記録しました'], ...screen });

export const requests = [
  open('/ui/transit', { shows: ['name="from"'] }), open(SEARCH, { shows: ['data-stations', 'id="route"'], hides: ['乗ったと記録'] }), open(`${SEARCH}?from=${encodeURIComponent('東京 & "駅"')}`, { shows: ['value="東京 &amp; &quot;駅&quot;"'], hides: ['乗ったと記録'] }),
  open(`${SEARCH}?from=${encodeURIComponent('東京 & <b>')}&to=${encodeURIComponent('品川')}`, { shows: ['東京 &amp; &lt;b&gt; → 品川', 'origin=%E6%9D%B1%E4%BA%AC%20%26%20%3Cb%3E&amp;destination=%E5%93%81%E5%B7%9D&amp;travelmode=transit"', '乗ったと記録'] }),
  both('GET', API, undefined, { path: RIDES, shows: ['東京 &lt;b&gt; → 品川', '2026/1/5 10:00:00 〜 2026/1/5 10:11:00 / 11 分 / 180 円', '&lt;i&gt;線', 'メモ\n2 行目', '記録: 2026/1/5 11:00:00', '🛰 自動 (最高 82 km/h)'], hides: ['新しい 50 件'] }),
  both('GET', `${API}?date=${DAY}`, undefined, { path: `${RIDES}?date=${DAY}`, shows: ['JR 東海道線', `value="${DAY}"`, '全部の日'] }), open(`${RIDES}?date=2020-01-01`, { shows: ['この日の乗車の記録はありません'] }), open(`${RIDES}?open=new`, { shows: ['乗車を記録', 'name="fare_yen"'] }),

  both('POST', API, { from_station: '東京', to_station: '品川 "x"' }, { path: `${SEARCH}/record`, form: { from_station: '東京', to_station: '品川 "x"' }, from: `${SEARCH}?from=a&to=b`, shows: ['乗車を記録しました', 'value="a"'] }),
  add({ from_station: '渋谷', to_station: '新宿', line_name: '山手線', train_type: '各停', departure_at: '2026-03-05T08:00', arrival_at: '2026-03-05T08:07', fare_yen: 170, duration_min: 7, notes: '混んでいた\n2 行目' },
    { from_station: ' 渋谷 ', to_station: '新宿', line_name: '山手線 ', train_type: '各停', departure_at: '2026-03-05T08:00', arrival_at: '2026-03-05T08:07', fare_yen: '170', duration_min: '7', notes: ' 混んでいた\n2 行目 ' }, { shows: ['渋谷 → 新宿', '170 円'] }),
  add({ from_station: 'a', to_station: 'b' }, { from_station: 'a', to_station: 'b', fare_yen: '0', duration_min: 'x' }), open(`${RIDES}/add`, { form: { ...FORM, from_station: 'a' }, status: 400, shows: ['出発の駅と到着の駅を入力してください'] }), both('POST', API, { from_station: 'a' }, { path: `${SEARCH}/record`, form: { from_station: 'a' }, status: 400 }),
  both('POST', '/api/transit/detect', undefined, { path: `${RIDES}/detect`, form: { x: '1' }, from: `${RIDES}?date=${DAY}`, shows: ['件を追加しました', `value="${DAY}"`] }), open(RIDES, { shows: ['始まり → 終わり'] }),
  open(`${RIDES}/2/delete`, { form: { confirm: 'この乗車の記録を削除しますか？' }, shows: ['この乗車の記録を削除しますか？'] }), both('DELETE', `${API}/2`, undefined, { path: `${RIDES}/2/delete`, form: { x: '1' }, from: RIDES, shows: ['削除しました'], hides: ['品川 → 渋谷'] }), both('DELETE', `${API}/x`, undefined, { path: `${RIDES}/x/delete`, form: { x: '1' }, status: 400 }),
];

export const variants = [
  { name: 'many', seed: (db) => { const ride = db.prepare("INSERT INTO transit_rides (from_station, to_station) VALUES (?, 'b')"); for (let i = 0; i < 60; i += 1) ride.run(`駅 ${i}`); }, requests: [open(RIDES, { shows: ['新しい 50 件です'] })] },
  { name: 'empty', seed: () => {}, requests: [open(RIDES, { shows: ['まだ乗車の記録がありません'] })] },
];
