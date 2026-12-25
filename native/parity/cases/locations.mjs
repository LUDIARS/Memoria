// 位置: 端末からの受信・一覧・圧縮・削除と、画面へ流す WebSocket
import { inUtc, makeRandom } from '../lib/samples.mjs';
import { watchLive } from '../lib/live.mjs';
import { refused, refusedAs } from '../lib/compare.mjs';

const KEY = 'secret-鍵 1';
const DAY = '2026-03-05';
const SEEDED = 900 + 300 + 200 + 100 + 60 + 50 + 2; // 始めに入れておく行。名前の無いものもある
const START = Date.parse(`${DAY}T10:00:00Z`); // 日本では 19 時。途中で日をまたぐ

/** 止まる・歩く・車・飛んだ点・同じ時刻が混ざった、1 台の 1 日。one(時刻, 緯度, 経度) で受け取る */
function walk(random, count, one) {
  let [at, lat, lon] = [START, 35.6812, 139.7671];
  for (let i = 0; i < count; i++) {
    const mode = random.int(20);
    const step = mode < 13 ? 0.0002 : mode < 18 ? 0.0009 : 0.02; // 20m ほどの揺れ・歩き・車
    const jump = random.int(60) === 0 ? 1.5 : 0;
    const spot = [lat + (random.next() - 0.5) * step + jump, lon + (random.next() - 0.5) * step];
    if (mode >= 13 && !jump) [lat, lon] = spot;
    if (random.int(12) !== 0) at += 1000 * (10 + random.int(300)); // ときどき同じ時刻が続く
    one(at, ...spot);
  }
}

export function seed(db) {
  const random = makeRandom(11);
  const add = db.prepare(`INSERT INTO gps_locations (user_id, device_id, recorded_at, lat, lon, accuracy_m, velocity_kmh, battery_pct, conn, raw_json, samples_count, samples_first_at, place_name, place_address, place_source, place_resolved_at)
    VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 1)`);
  const device = (user, name, count, time = (at) => new Date(at).toISOString()) => walk(random, count, (at, lat, lon) => {
    const merged = random.int(9) === 0;
    add.run(user, name, time(at), lat, lon, random.pick([5, 14.5, null]), random.pick([0, 3.25, null]), random.pick([80, 55.5, null]), random.pick(['w', 'm', null]), random.pick(['{"a":1}', null]),
      merged ? 2 + random.int(5) : random.int(40) === 0 ? 0 : 1, merged ? new Date(at - 60_000).toISOString() : random.int(30) === 0 ? '' : null,
      ...random.pick([['東京駅', '千代田区', 'places'], [null, '千代田区', 'geocode'], [null, null, null]]));
  });
  device('me', 'phone', 900);
  device('me', '時計', 300);
  device('me', null, 200);
  device('me', '', 100); // 端末の名前の空と NULL は、圧縮では同じに扱われる
  device('me', 'sql', 60, (at) => new Date(at).toISOString().slice(0, 19).replace('T', ' '));
  device('ほかの人', 'phone', 50);
  add.run('me', 'two', `${DAY}T01:00:00.000Z`, 1, 2, null, null, null, null, null, 1, null, null, null, null);
  add.run('me', 'two', `${DAY}T02:00:00.000Z`, 1, 2, null, null, null, null, null, 1, null, null, null, null);
  const ride = db.prepare('INSERT INTO transit_rides (recorded_at, from_station, to_station, line_name, departure_at, arrival_at, duration_min, fare_yen) VALUES (?, ?, ?, ?, ?, ?, ?, ?)');
  ride.run(`${DAY}T09:00:00.000Z`, '東京', '品川', '山手線', `${DAY}T08:00:00.000Z`, `${DAY}T08:11:00.000Z`, 11, 180);
  ride.run(`${DAY}T07:00:00.000Z`, '品川', '', null, null, null, null, null);
}

const read = (path) => ({ path });
// 場所の名前は裏で調べる (鍵が無いので、どれもすぐ「失敗」になる)。中身は place-names.mjs
const allNamed = (seeded) => ({ path: '/api/locations/recent?limit=500', note: '名前を調べ終わるまで待つ', until: (body) => body.points.every((point) => point.place_source !== null || point.id <= seeded) });
const send = (body, extra = {}) => ({ method: 'POST', path: '/api/locations/ingest', body, ...extra });
const patch = (body) => ({ method: 'PATCH', path: '/api/tracks/settings', body });
const compress = (body) => ({ method: 'POST', path: '/api/locations/compress', body });
const basic = (user, pass) => `Basic ${Buffer.from(`${user}:${pass}`).toString('base64')}`;

// OwnTracks (HTTP モード) が送る形
const owntracks = (tst, lat, lon, more = {}) => ({
  _type: 'location', acc: 14, alt: 38, batt: 81, bs: 1, cog: 270, conn: 'w', created_at: tst + 1, lat, lon, m: 1, t: 'u', tid: 'KM', topic: 'owntracks/user/iphone', tst, vac: 5, vel: 0, ...more,
});
const overland = { locations: [{ type: 'Feature', geometry: { type: 'Point', coordinates: [139.7, 35.6] }, properties: { timestamp: `${DAY}T00:00:00Z`, device_id: 'x', battery_level: 0.8 } }], current: {} };
const TST = START / 1000 + 5 * 86400;

const listed = [
  ...['', 'limit=3', 'limit=0', 'limit=2.5', 'limit=2.51', 'limit=abc', 'limit=1e9', 'limit=-4', 'limit=5&device=phone', 'limit=5&device=', 'limit=5&device=none',
    'limit=20&decimate=100', 'limit=1&decimate=100', 'limit=500&decimate=1000', 'decimate=', 'decimate=-5', 'decimate=x', 'decimate=0.5&limit=4.5'].map((query) => read(`/api/locations/recent?${query}`)),
  read('/api/locations/latest'),
  ...[`date=${DAY}`, 'date=2026-03-06', 'date=2026-3-5', 'date=x', 'date=', 'date=2020-01-01', `date=${DAY}%0A`,
    `from=${DAY}T12:00:00.000Z&to=${DAY}T14:00:00.000Z`, `from=${DAY}T20:00:00.000Z&device=phone`, 'to=2026-03-01', 'from=&to=&device=', `device=sql&from=${DAY}`, 'device=%E6%99%82%E8%A8%88&to=2026-03-05T13'].map((query) => read(`/api/locations?${query}`)),
  read('/api/locations'),
  ...['', '?limit=1', '?limit=0', '?limit=', '?limit=x', '?limit=-1', '?limit=1.5', '?limit=99999'].map((query) => read(`/api/locations/days${query}`)),
  { path: '/api/tracks/settings' },
];

export const watch = watchLive({
  path: '/ws/locations',
  group: (message) => message.type,
  handshakes: [
    { path: '/ws/locations' }, { path: '/ws/locations?x=1' }, { path: '/ws/locations', headers: { host: 'localhost:5180', origin: 'http://localhost:5180' } }, ...[{ origin: 'http://localhost:3000' }, { host: 'evil.example' }].map((headers) => refused({ path: '/ws/locations', headers })),
    { path: '/ws/locations', headers: { 'sec-websocket-extensions': 'permessage-deflate' } },
    { path: '/ws/locations', headers: { 'sec-websocket-key': 'short' } },
  ],
});

export const requests = [
  ...listed,
  patch({}), patch({ decimate_meters: 25 }), patch({ decimate_meters: '12.50', show_polyline: true }), patch({ show_polyline: 0 }), patch({ decimate_meters: -1 }), patch({ decimate_meters: 1000.5 }),
  patch({ decimate_meters: 'x', show_polyline: true }), patch({ decimate_meters: null }), patch({ decimate_meters: [7] }), patch('壊れた'), patch({ show_polyline: 'no' }),
  { path: '/api/tracks/settings' }, read('/api/locations/recent?limit=9'),
  patch({ decimate_meters: 1e-7 }), read('/api/locations/recent?limit=9'), patch({ decimate_meters: 0 }),

  // 1 点目と 2 点目は行になり、近い点が続く間は 2 点目が動く
  ...[0, 1, 2, 3].map((i) => send(owntracks(TST + i * 60, 34.7 + i * 0.0001, 135.5), { headers: { 'x-limit-u': 'user', 'x-limit-d': 'iphone' } })),
  send(owntracks(TST + 180, 34.7, 135.5), { note: '同じ時刻' }),
  send(owntracks(TST + 240, 34.71, 135.5, { vel: 32, conn: 'm' })),
  send(owntracks(TST + 30, 34.7, 135.5), { note: '遅れて届いた' }),
  send({ _type: 'location', lat: 34.7, lon: 135.5, tst: TST + 0.0019 }, { headers: { 'x-limit-d': 'ヘッダー'.replace(/./g, 'h') } }),
  send({ _type: 'lwt', tst: TST }), send({ _type: 'transition', lat: 34.7, lon: 135.5, tst: TST, event: 'enter', desc: '家 😀' }), send(overland),
  send({ lat: 1, lon: 2, device_id: 'hand', recorded_at: `${DAY}T00:00:00.000Z`, user_id: 'だれか', accuracy_m: 1.5, altitude_m: -3, velocity_kmh: 0, course_deg: 359.9, battery_pct: 100, conn: 'o', 10: 'b', 9: 'a' }),
  send({ lat: '1.5', lon: '0x10', device_id: '', tid: 'tid', acc: '5', alt: null, accuracy_m: null, conn: 5, user_id: 5, recorded_at: 5 }),
  send({ lat: null, lon: true, tst: '1770000000', device_id: 'odd' }), send({ lat: [3], lon: 4, tst: -1.5, device_id: 'odd' }), send({ lat: -90, lon: 180, tst: 1e10, device_id: 'odd' }), refusedAs(400, send({ lat: 90, lon: -180, device_id: 'odd', recorded_at: 'いつか' })),
  refusedAs(400, send({ lat: 1, lon: 2, tst: 1e300 })), send({ lat: 90.0001, lon: 2 }), send({ lat: 1, lon: -181 }), send({ lat: 'x', lon: 2 }), send({ lat: 1 }), send({ lat: 1, lon: '1e999' }),
  send({}), send('[]'), send('null'), send('5'), send('"x"'), send(''), send('壊れた'), send('[1,2]'),
  allNamed(SEEDED), read('/api/locations/recent?limit=20'),
  read('/api/locations?date=2026-03-10'), read('/api/locations/latest'),

  compress({ device_id: '時計' }), compress({ device_id: 'two' }), compress({ device_id: 'なし' }), compress({ threshold: 5, device_id: 'phone' }), compress({ threshold: 'x' }), compress(), compress('壊れた'),
  compress({ threshold: '5000' }), compress({ threshold: -1, device_id: '' }), compress({ threshold: 1e9 }),
  ...listed.slice(0, 6), read(`/api/locations?date=${DAY}`), read('/api/locations'), read('/api/locations/days'),
  { method: 'DELETE', path: '/api/locations' }, { method: 'DELETE', path: '/api/locations?older_than=' }, { method: 'DELETE', path: '/api/locations?older_than=2020-01-01' },
  { method: 'DELETE', path: `/api/locations?older_than=${DAY}T14:00:00.000Z` },
  read('/api/locations/days'),
  { path: '/api/locations/resolve-debug' },
];

const off = (name) => (db) => { seed(db); db.exec(`INSERT INTO app_settings (key, value) VALUES ('features.tracks.${name}', '0')`); };
const locked = [
  ...[{}, { 'x-memoria-ingest-key': 'k' }, { 'x-memoria-ingest-key': 'K' }, { 'x-memoria-ingest-key': ' k ' }, { 'x-memoria-ingest-key': '', authorization: 'Bearer  k ' }, { authorization: 'bearer k' }, { authorization: 'Bearer x' },
    { authorization: basic('user', 'k') }, { authorization: basic('k', 'user') }, { authorization: basic('', 'k') }, { authorization: basic('user', 'a:k') }, { authorization: 'Basic !!!' }, { authorization: `Basic ${Buffer.from('k').toString('base64')}` },
    { 'x-memoria-ingest-key': 'x', authorization: basic('user', 'k') }].map((headers, i) => send(owntracks(TST + i * 1000, i, i), { headers })),
  send('壊れた', { headers: { authorization: 'Bearer k' } }), send('壊れた'),
  { method: 'DELETE', path: '/api/locations?older_than=2020-01-01' }, { method: 'DELETE', path: '/api/locations?older_than=2020-01-01', headers: { authorization: 'Bearer k' } },
  { method: 'POST', path: '/api/locations/compress' }, allNamed(0),
];
export const variants = [
  inUtc({ seed, requests: [...listed, compress(), read('/api/locations/days')] }),
  { name: 'disabled', seed: off('enabled'), requests: [send(owntracks(TST, 1, 2)), compress(), { method: 'DELETE', path: '/api/locations?older_than=2030' }, { method: 'POST', path: '/api/locations/resolve-all' }, ...listed.slice(0, 20), patch({}), { path: '/api/tracks/settings' }] },
  { name: 'hidden', seed: off('visible'), requests: [...listed.filter(({ path }) => !/=(x|abc|-\d|\d\.\d)/.test(path)), send(owntracks(TST, 1, 2))] },
  { name: 'key', seed: (db) => db.exec("INSERT INTO app_settings (key, value) VALUES ('locations.ingest_key', ' k ')"), env: { LOCATIONS_INGEST_KEY: 'x' }, requests: locked },
  { name: 'key-env', seed: () => {}, env: { LOCATIONS_INGEST_KEY: 'k' }, requests: locked },
  { name: 'key-kanji', seed: (db) => db.prepare("INSERT INTO app_settings (key, value) VALUES ('locations.ingest_key', ?)").run(KEY), requests: [send(owntracks(TST, 1, 2), { headers: { authorization: basic('ユーザー', KEY) } }), send(owntracks(TST, 1, 2), { headers: { authorization: basic('u', '鍵') } }), allNamed(0)] },
  { name: 'empty', seed: () => {}, requests: [...listed, compress()] },
];
