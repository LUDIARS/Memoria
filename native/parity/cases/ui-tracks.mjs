// 画面: ログ > 軌跡。見せる記録と、受け口の鍵を作る・なくす操作。地図の JS は ui-script.mjs で確かめる
import { fakeCommands } from '../lib/fake-commands.mjs';
import { fixRow as fixFailures } from '../lib/screens.mjs';

const TRACKS = '/ui/worklog/tracks';
const DAY = '2026-03-05';

/** 作った鍵は乱数なので、長さだけを比べる */
export function fixRow(table, row) {
  return table === 'app_settings' && row.key === 'locations.ingest_key' ? { ...row, value: `<${row.value.length} 文字>` } : fixFailures(table, row);
}

function seed(db) {
  const place = db.prepare("INSERT INTO work_locations (name, latitude, longitude, wifi_ssids, is_home, created_at) VALUES (?, ?, ?, ?, ?, '2026-01-01 00:00:00')");
  place.run('自宅 <b>', 35.7, 139.7, 'cafe', 1);
  place.run('会社 & 倉庫', 35.68, 139.76, '', 0);
  const fix = db.prepare('INSERT INTO gps_locations (user_id, device_id, recorded_at, lat, lon, accuracy_m, velocity_kmh, place_name, place_address, place_source) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)');
  const stay = (from, minutes, lat, lon, name) => {
    for (let at = 0; at <= minutes; at += 5) fix.run('me', '<端末>', new Date(Date.parse(from) + at * 60_000).toISOString(), lat, lon, 12.4, at === 0 ? 3.6 : null, name, name && '東京都 "千代田区"', name && 'places');
  };
  stay(`${DAY}T00:00:00Z`, 90, 35.68, 139.76, '会社 <i>');
  stay(`${DAY}T04:00:00Z`, 65, 35.7, 139.7, null);
  stay('2026-03-04T16:00:00Z', 10, 35.7, 139.7, null);		// 日本では 3/5 の 1 時
  stay('2026-02-01T00:00:00Z', 10, 35.7, 139.7, '');
  db.prepare("INSERT INTO activity_events (kind, occurred_at, source, content) VALUES ('git_commit', ?, 'x', 'x')").run(`${DAY}T04:30:00.000Z`);
}

const open = (path, more = {}) => ({ screen: { path, ...more } });
const both = (method, path, screen, note) => ({ method, path, screen, note });
const SETTINGS = '/api/locations/settings';

const requests = [
  open(`${TRACKS}?date=${DAY}`, { shows: [`data-date="${DAY}"`, 'data-decimate="0" data-line="true"', 'date=2026-03-04', '会社 &amp; 倉庫', '自宅 &lt;b&gt;', '09:00〜13:00 (4時間)', '仕事中', 'git_commit: 1', '会社 &lt;i&gt;', '東京都 &quot;千代田区&quot;', '(場所を調べ中…)', '&lt;端末&gt;', '±12m', '2026/3/5 (木)', '地図の鍵', '未設定', '受け口の鍵がまだ'], hides: ['会社 <i>', 'id="track-map"', 'unsafe-eval'] }),
  open(`${TRACKS}?date=2026-02-01`, { shows: ['data-date="2026-02-01"', '1 時間以上いた記録はありません'] }), open(`${TRACKS}?date=x`, { shows: ['data-stats'], hides: ['data-date="x"'] }), open(TRACKS, { shows: ['data-part="track-day track-stays track-days"'] }),
  open(`${TRACKS}/recent`, { shows: ['id="track-recent"', 'https://www.google.com/maps?q=35.68,139.76', '35.68000,139.76000'] }), open(`${TRACKS}/connection`, { shows: ['id="track-connection"', '<dd>cafe</dd>', '<dd>自宅 &lt;b&gt;</dd>', '📶 WiFi の名前'] }), open(`${TRACKS}/guide`, { shows: ['MEMORIA_MQTT_BROKER=off', 'role="dialog"'] }),
  { screen: { path: `${TRACKS}/key/make`, form: { confirm: '新しい鍵を作りますか？' }, shows: ['はい'] }, note: '確かめるまで作らない' },
  both('POST', `${SETTINGS}/regenerate`, { path: `${TRACKS}/key/make`, form: {}, from: TRACKS, shows: ['今だけ', 'data-copy="', 'id="track-key" class="panel" open', '(設定済み)', '受け口の鍵はあります'] }), open(TRACKS, { shows: ['(設定済み)', '今の鍵は使えなくなり'], hides: ['data-copy="'] }),
  both('POST', `${SETTINGS}/regenerate`, { path: `${TRACKS}/key/make`, form: {}, shows: ['data-copy="'] }, '作り直す'),
  { screen: { path: `${TRACKS}/key/clear`, form: { confirm: '受け口の鍵をなくしますか？' }, shows: ['はい'] }, note: '確かめるまでなくさない' }, both('DELETE', `${SETTINGS}/key`, { path: `${TRACKS}/key/clear`, form: { x: '1' }, from: `${TRACKS}?date=${DAY}`, shows: ['鍵をなくしました', '未設定', `data-date="${DAY}"`] }),
];

const withSettings = (values) => (db) => {
  seed(db);
  const add = db.prepare('INSERT INTO app_settings (key, value) VALUES (?, ?)');
  for (const [key, value] of Object.entries(values)) add.run(key, value);
};
// 本物の WiFi は読まない
const commands = fakeCommands({ nmcli: 'yes:cafe:AA\\:BB\n' });
const { env } = commands;
process.on('exit', commands.stop);

export { seed, requests, env };
export const variants = [
  { name: 'map', seed: withSettings({ 'maps.api_key': 'AIza-k', 'tracks.decimate_meters': '7.5', 'tracks.show_polyline': 'false', 'locations.ingest_key': 'k'.repeat(32) }), env, requests: [open(`${TRACKS}?date=${DAY}`, { shows: ['id="track-map" class="map track-map" data-lat="35.7" data-lon="139.7"', 'data-decimate="7.5" data-line="false"', '乗り物'], hides: ['AIza-k', '地図の鍵', 'k'.repeat(32)] })] },
  { name: 'hidden', seed: withSettings({ 'features.tracks.visible': '0' }), env, requests: [open(`${TRACKS}?date=${DAY}`, { shows: ['軌跡を表示しない設定', 'まだ記録がありません'], hides: ['&lt;端末&gt;', 'href="/ui/worklog/tracks">🗺'] })] },
  { name: 'empty', seed: () => {}, env, requests: [open(TRACKS, { shows: ['まだ記録がありません', '1 時間以上いた記録はありません', '最後</dt><dd>—'] })] },
  { name: 'key-env', seed: () => {}, env: { ...env, LOCATIONS_INGEST_KEY: 'from-env-0123456789' }, requests: [open(TRACKS, { shows: ['(環境変数で決めています)'], hides: ['from-env-0123456789'] })] },
];
