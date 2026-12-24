// 作業場所: 一覧と編集・いまいる場所の判定 (位置と WiFi)・場所の名前の問い合わせ・その日の仕事のまとまり
import { fakeCommands } from '../lib/fake-commands.mjs';
import { startOutside } from '../lib/outside.mjs';
import { inUtc, makeRandom, sqlTime } from '../lib/samples.mjs';

const DAY = '2026-03-05';
const SPOTS = { 自宅: [35.7, 139.7], 会社: [35.68, 139.76], 'My HOME 2': [35.6, 139.6], 公園: [35.68, 139.7605] };

export function seed(db) {
  const place = db.prepare('INSERT INTO work_locations (name, address, latitude, longitude, wifi_ssids, is_home, radius_m, shareable, created_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)');
  Object.entries(SPOTS).forEach(([name, [lat, lon]], i) => place.run(name, i % 2 ? `住所 ${i}` : null, lat, lon, ['Home-5G, home', null, ' , Cafe ,', '会社WiFi'][i], i === 0 ? 1 : 0, [null, 120.5, 0, 3000][i], i % 2, `2026-01-0${i + 1} 00:00:00`));
  place.run('位置の無い場所', '', null, null, 'cafe,Office', 0, null, 0, '2026-02-01 00:00:00');
  place.run('緯度だけ', '', 35.68, null, '', 0, null, 0, '2026-02-01 00:00:00');

  const random = makeRandom(21);
  const fix = db.prepare('INSERT INTO gps_locations (user_id, recorded_at, lat, lon) VALUES (?, ?, ?, ?)');
  const stay = (name, from, hours, time = (at) => new Date(at).toISOString()) => {
    for (let at = from; at < from + hours * 3_600_000; at += 1000 * (30 + random.int(400))) {
      const far = random.int(25) === 0 ? 0.01 : 0.0002; // ときどき飛ぶ
      fix.run('me', time(at), SPOTS[name][0] + (random.next() - 0.5) * far, SPOTS[name][1] + (random.next() - 0.5) * far);
      if (random.int(10) === 0) fix.run('me', time(at), ...SPOTS[name]); // 同じ時刻
    }
  };
  const start = Date.parse(`${DAY}T00:00:00Z`);
  stay('自宅', start - 6 * 3_600_000, 5);
  stay('会社', start, 4);
  stay('公園', start + 5 * 3_600_000, 0.5);
  stay('My HOME 2', start + 6 * 3_600_000, 3, sqlTime);
  stay('自宅', start + 10 * 3_600_000, 9);
  fix.run('ほか', new Date(start).toISOString(), ...SPOTS.会社);
  fix.run('me', '2026-04-01T01:00:00+09:00', ...SPOTS.会社);
  fix.run('me', '2026-04-01T02:30:00+09:00', ...SPOTS.会社);
  fix.run('me', '2026-04-01T04:00:00', ...SPOTS.会社); // 時差の無い時刻と混ざる
  const event = db.prepare('INSERT INTO activity_events (kind, occurred_at, source, content) VALUES (?, ?, ?, ?)');
  for (let i = 0; i < 60; i++) event.run(random.pick(['git_commit', 'claude_code_prompt', '3', 'task_done']), new Date(start + random.int(12 * 3600) * 1000).toISOString(), 'x', `内容 ${i}`);
}

const post = (path, body) => ({ method: 'POST', path, body });
const patch = (id, body) => ({ method: 'PATCH', path: `/api/work-locations/${id}`, body });
const checkin = (latitude, longitude) => post('/api/work-locations/checkin', { latitude, longitude });
const wifi = (ssid) => post('/api/work-locations/wifi-checkin', { ssid, bssid: 'aa' });
const lists = ['', '?limit=2', '?limit=2&offset=1', '?limit=0', '?limit=-1', '?limit=x&offset=x', '?limit=9999&offset=-3', '?limit=1.5', '?offset=100'].map((query) => ({ path: `/api/work-locations${query}` }));
const sessions = [DAY, '2026-03-06', '2026-03-04', '2026-04-01', '2020-01-01', '', 'x', '2026-3-5'].map((date) => ({ path: `/api/work-sessions?date=${date}` }));
const withoutLegatus = (body) => { delete body.settings.legatus_enabled; return body; };
const setting = (body) => ({ method: 'PATCH', path: '/api/privacy/settings', body, intended: withoutLegatus });

const editing = [
  { ...post('/api/work-locations', { name: ' 喫茶店 ', address: ' 東京 ', latitude: '35.5', longitude: 139.5, description: '静か\n', url: ' https://a.test/ ', tags: ' a,b ', wifi_ssids: ' Cafe,CAFE-5G ', is_home: 1, shareable: 'x', radius_m: 200 }), nextSecond: true },
  post('/api/work-locations', { name: 5, address: 5, latitude: '', longitude: null, radius_m: '', is_home: false }),
  post('/api/work-locations', { name: '半径', latitude: 'x', longitude: [1], radius_m: 0 }), post('/api/work-locations', { name: '半径', radius_m: '2.5' }), post('/api/work-locations', { name: '半径', radius_m: 1e9, latitude: 1e400 }),
  post('/api/work-locations', { name: '  ' }), post('/api/work-locations', {}), post('/api/work-locations', '壊れた'), post('/api/work-locations', { name: null }),
  { ...patch(7, { name: ' 名前 ', address: ' 残る空白 ', latitude: '1.25', longitude: '', radius_m: '30', is_home: true, shareable: false, tags: null, id: 99, owner_user_id: 'x' }), nextSecond: true },
  patch(7, { latitude: null, radius_m: null, url: 5, wifi_ssids: null, description: '' }), patch(7, { is_home: 1, radius_m: -5, name: null }), patch(7, { radius_m: 0.25, latitude: 'x' }), patch(7, { radius_m: 'x' }), patch(7, {}), patch(7, { name: '' }), patch(7, '壊れた'),
  patch(999, { name: 'x' }), patch('x', { name: 'x' }), patch('1.5', {}), patch('0x2', { is_home: true }),
  { method: 'DELETE', path: '/api/work-locations/8' }, { method: 'DELETE', path: '/api/work-locations/8' }, { method: 'DELETE', path: '/api/work-locations/x' },
  ...lists,
];
const presence = [
  checkin(35.7, 139.7), checkin(35.7003, 139.7), checkin(35.7005, 139.7), checkin(35.68, 139.76), checkin('35.68', '139.7604'), checkin(35.69, 139.77), checkin(35.69, 139.77), checkin(10, 10), checkin(10, 10), checkin(null, 1), checkin('', 0), checkin('x', 1),
  post('/api/work-locations/checkin', { latitude: 1 }), post('/api/work-locations/checkin', '壊れた'),
  wifi('HOME'), wifi(' home-5g '), wifi('Cafe'), wifi('会社WiFi'), wifi('会社wifi'), wifi('知らない'), wifi(''), wifi(5), post('/api/work-locations/wifi-checkin', {}),
  checkin(35.7, 139.7), wifi('会社WiFi'), wifi('会社WiFi'),
];

const ANSWERS = {
  1: { place_id: 1, osm_id: 123, lat: '35.68', lon: '139.76', category: 'amenity', type: 'cafe', name: ' 喫茶 😀 ', display_name: '喫茶, 千代田区, 東京都', address: { road: '道' } },
  2: { name: '', display_name: '丸の内, 千代田区', address: { road: '道', shop: '店' }, lat: 'x' },
  3: { display_name: `${'長'.repeat(130)}, ${'い'.repeat(300)}` },
  4: [], 5: {}, 6: { name: 7, display_name: null, address: null, lat: 1.5, lon: null, type: null },
};
const places = (req, res) => {
  const lat = new URL(req.url, 'http://x').searchParams.get('lat');
  if (lat === '7') { res.writeHead(429); res.end('slow down'); return; }
  res.writeHead(200, { 'content-type': 'application/json' });
  res.end(lat === '8' ? '<html>' : JSON.stringify(ANSWERS[lat]));
};
const named = (latitude, longitude = 139.75) => post('/api/work-locations/resolve-place', { latitude, longitude });
const maskReason = (text) => text.replace(/("error":"place api: ).*/, '$1<理由>');

const commands = fakeCommands({ iwgetid: { output: { '-r': 'Home-5G\n', '-ar': 'AA:BB:CC:00:11:22\n' } } });

export async function setup() {
  const outside = await startOutside(() => ({ '/reverse': places }), { headers: ['user-agent', 'accept', 'accept-language'] });
  if (!outside) console.log('note workplaces: 198.51.100.7 が無いので、場所の名前の問い合わせは比べません');
  const asking = outside ? [
    ...[1, 2, 3, 4, 5, 6, '7', 8].map((lat) => ({ ...named(lat), rewrite: maskReason })), named(1, 1e-7), named('x'), named(undefined), post('/api/work-locations/resolve-place', '壊れた'),
  ] : [];
  return {
    seed: (db) => {
      seed(db);
      if (outside) db.prepare("INSERT INTO app_settings (key, value) VALUES ('places.api.url', ?), ('places.api.ua', 'Test/1.0')").run(`${outside.base}/reverse//`);
    },
    env: commands.env,
    requests: [
      ...lists, ...sessions, ...asking, { path: '/api/wifi/current' }, ...presence, ...editing, { path: '/api/wifi/current' },
      setting({ workplace_match_radius_m: 2000, workplace_max_speed_kmh: 0 }), ...sessions, checkin(35.69, 139.77),
      setting({ workplace_max_speed_kmh: 200 }), ...sessions.slice(0, 4), setting({ workplace_max_speed_kmh: 0.5, workplace_match_radius_m: 20 }), ...sessions.slice(0, 4),
      setting({ workplace_geo_enabled: false }), { path: '/api/wifi/current' }, checkin(35.7, 139.7), checkin('x', 1), wifi('home'), wifi(''),
    ],
    check: outside?.check,
    stop: async () => { await outside?.stop(); },
  };
}

const network = (name, outputs) => {
  const { env, stop } = fakeCommands(outputs);
  return { name, seed, env, setup: async () => ({ stop }), requests: [{ path: '/api/wifi/current' }] };
};
export const variants = [
  inUtc({ seed, requests: sessions }),
  network('nmcli', { nmcli: 'no:Other:11\\:22\nyes:My\\:Net:AA\\:BB\\:CC\nyes:later:x\n', iwgetid: { output: 'こわれた', code: 1 } }),
  network('nmcli-bssid', { nmcli: 'yes::AA\\:BB\r\n', iwgetid: { output: { '-r': ' \n', '-ar': 'zz' } } }),
  network('nmcli-none', { nmcli: 'no:Other:1\n--\n' }),
  network('no-commands', {}),
  { name: 'empty', seed: () => {}, requests: [...lists, ...sessions, checkin(1, 1), wifi('x')] },
];
process.on('exit', commands.stop);
