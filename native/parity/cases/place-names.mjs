// 場所の名前: 届いた点を、近くの分かっている点・施設・住所の順に調べる。Google は偽の相手
import { startMaps } from '../lib/fake-maps.mjs';
import { watchLive } from '../lib/live.mjs';

const OK = (address, more = {}) => ({ status: 'OK', results: [{ formatted_address: address, ...more }] });
const ZERO = { status: 'ZERO_RESULTS', results: [] };
/** 緯度の整数の分で決める。fine は細かい種類での住所、wide は全部の種類での住所 */
const SCENES = {
  1: { places: { places: [{ displayName: { text: '東京タワー', languageCode: 'ja' }, formattedAddress: '日本、東京都港区芝公園4', shortFormattedAddress: '東京都港区' }, { displayName: { text: '2 つ目' } }] } },
  2: { places: { places: [{ displayName: { text: '短い住所なし' }, formattedAddress: '長い住所' }] } },
  3: { places: { places: [{ formattedAddress: '名前なし' }] } },
  4: { places: {}, fine: OK('日本、 〒100-0001 東京都千代田区') },
  5: { places: { places: [] }, fine: ZERO, wide: OK('日本、大阪府') },
  6: { places: { places: [{ displayName: { text: '' }, shortFormattedAddress: '' }] }, fine: ZERO, wide: ZERO },
  7: { places: { status: 403, text: '{"error":{"message":"Requests from referer <empty> are blocked."}}' }, fine: { status: 'REQUEST_DENIED', error_message: '鍵が違う' }, wide: { status: 'REQUEST_DENIED', error_message: '鍵が違う' } },
  8: { places: { status: 500, text: 'あ'.repeat(1000) }, fine: { status: 404, text: '' }, wide: { status: 'OVER_QUERY_LIMIT' } },
  9: { places: null, fine: { status: 'OK', results: [] }, wide: { status: 'OK' } },
  10: { places: { text: '壊れた' }, fine: { text: '{' }, wide: OK('海外の住所, Paris') },
  11: { places: { places: [null] }, fine: OK(''), wide: OK('使わない') },
  12: { places: { places: [{}] }, fine: OK('日本、'), wide: {} },
  13: { places: undefined, fine: OK('遅い相手のあと') }, // 5 秒で諦めて、次へ
  14: { places: {}, fine: null, wide: null },
  15: { places: {}, fine: { status: 'OK', results: [{}] } },
  16: { places: {}, fine: ZERO, wide: { results: [] } },
};

const send = (lat, lon, more = {}) => ({ method: 'POST', path: '/api/locations/ingest', body: { lat, lon, device_id: `d${lat}`, recorded_at: '2026-03-05T00:00:00.000Z', ...more } });
const known = { path: '/api/locations/recent?limit=1', note: '調べ終わるまで待つ', until: (body) => body.points[0].place_source !== null };
const sendAndWait = (...args) => [send(...args), known];
const resolve = (body) => ({ method: 'POST', path: '/api/locations/resolve-all', body });
const maskReason = (json) => json.replace(/http:\/\/127\.0\.0\.1:\d+\/(places|maps)\//g, 'https://$1.googleapis.com/').replace(/"ts":\d+/g, '"ts":0').replace(/"error":"(?:\\.|[^"\\])*"/g, '"error":"<理由>"');
const debug = { path: '/api/locations/resolve-debug', rewrite: maskReason };
const recent = { path: '/api/locations/recent?limit=60' };

const live = watchLive({ path: '/ws/locations', group: (message) => message.type });
const answer = ({ path, query, body }) => {
  if (path.startsWith('/heartrails')) return {}; // 駅の一覧は stations.mjs
  const at = body ? body.locationRestriction.circle.center.latitude : Number(query.get('latlng').split(',')[0]);
  const scene = SCENES[Math.floor(at)] ?? { places: {}, fine: {}, wide: {} };
  return path.startsWith('/places') ? scene.places : query.has('result_type') ? scene.fine : scene.wide;
};
const key = (db) => db.exec("INSERT INTO app_settings (key, value) VALUES ('maps.api_key', 'k&y 1')");
const withMaps = (suite) => async () => ({ ...await startMaps(answer), ...suite });

const NEAR = 9 / 111_320;
export const watch = live;
export const setup = withMaps({
  seed: key,
  requests: [
    ...Object.keys(SCENES).flatMap((scene) => sendAndWait(Number(scene) + 0.123456789, -139.5 + Number(scene) / 7)),
    ...sendAndWait(1.123456789 + NEAR, -139.5 + 1 / 7, { device_id: 'near' }), // 近くの名前を使う
    ...sendAndWait(1.123456789 - NEAR, -139.5 + 1 / 7 + NEAR, { device_id: 'near2' }),
    ...sendAndWait(1.123456789 + 20 / 111_320, -139.5 + 1 / 7, { device_id: 'far' }),
    ...sendAndWait(3.123456789, -139.5 + 3 / 7, { device_id: 'same' }), ...sendAndWait(6.123456789, -139.5 + 6 / 7, { device_id: 'failed before' }),
    ...sendAndWait(89.99999, 1e-7, { device_id: 'pole' }), ...sendAndWait(0, 0, { device_id: 'zero' }),
    // 止まっている端末の行は、名前が分かったあとも動く
    ...sendAndWait(2.5, 2, { device_id: 'still' }), ...sendAndWait(2.50001, 2, { device_id: 'still', recorded_at: '2026-03-05T00:01:00.000Z' }), ...sendAndWait(2.50002, 2, { device_id: 'still', recorded_at: '2026-03-05T00:02:00.000Z', note: 1 }),
    debug, recent, resolve({ step_ms: 0 }), resolve({ step_ms: 0, reset: true, limit: 3 }), debug, resolve({ step_ms: 1, reset: 1, limit: 100 }), resolve({ step_ms: '5', reset: 'true' }), recent, debug,
  ],
});

function seedBacklog(db) {
  const add = db.prepare("INSERT INTO gps_locations (user_id, device_id, recorded_at, lat, lon, place_name, place_address, place_source, place_resolved_at) VALUES (?, 'p', ?, ?, ?, ?, ?, ?, ?)");
  add.run('me', '2026-03-01T00:00:00Z', 20, 20, '家', '自宅の住所', 'places', 100);
  add.run('me', '2026-03-01T00:01:00Z', 20, 20, '新しい名前', null, 'cached', 200);
  add.run('me', '2026-03-01T00:02:00Z', 20.00001, 20, null, null, 'failed', 300);
  add.run('me', '2026-03-01T00:03:00Z', 21, 21, '', '', 'geocode', 100); // 名前が無ければ聞きに行く
  [[20, 20.00005], [21, 21], [1.5, 7], [4.5, 7], [6.5, 7], [20, 20.0002]].forEach(([lat, lon], i) => add.run(i % 2 ? 'me' : 'ほか', `2026-03-02T00:0${i}:00Z`, lat, lon, null, null, null, null));
}
const waitAll = { path: '/api/locations/recent?limit=60', until: (body) => body.points.every((point) => point.place_source !== null) };
const off = (name) => (db) => db.exec(`INSERT INTO app_settings (key, value) VALUES ('features.tracks.${name}', '0')`);

export const variants = [
  { name: 'backlog', setup: withMaps({ seed: (db) => { key(db); seedBacklog(db); }, requests: [waitAll, debug] }) },
  { name: 'no-key', setup: withMaps({ seed: seedBacklog, requests: [resolve({ step_ms: 0, limit: 2 }), resolve({ step_ms: 'x', limit: 2.5 }), resolve({ step_ms: null, limit: -1 }), resolve('壊れた'), resolve({ step_ms: 0, reset: true }), ...sendAndWait(1.5, 9), debug, recent] }) },
  { name: 'odd-limit', setup: withMaps({ requests: [resolve({ limit: 'x' }), resolve({ limit: null }), resolve({ limit: 0 }), resolve({ step_ms: -5 }), debug] }) },
  { name: 'disabled', setup: withMaps({ seed: off('enabled'), requests: [resolve({}), debug] }) },
];
