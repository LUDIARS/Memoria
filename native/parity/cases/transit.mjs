// 移動: 駅の検索・乗車の記録・GPS からの乗車の検出 (/api/transit)
import { startMaps } from '../lib/fake-maps.mjs';
import { inUtc, makeRandom } from '../lib/samples.mjs';

const DAY_MS = 86_400_000;
const START = Date.parse('2026-01-05T00:00:00Z');
const M = 1 / 111_000; // 緯度で 1m ほど

// [駅, 緯度, 経度, 県, 路線…]。乗り換え駅は路線ごとに行があり、座標が少しずれるものもある
const STATIONS = [
  ['東京', 35.6812, 139.7671, '東京都', '山手線', '丸ノ内線', '東海道新幹線'], ['大手町', 35.6847, 139.7660, '東京都', '丸ノ内線', '千代田線', '半蔵門線'], ['新宿', 35.6896, 139.7006, '東京都', '山手線', '中央線', '小田急線'],
  ['新宿三丁目', 35.6908, 139.7063, '東京都', '丸ノ内線'], ['西新宿', 35.6945, 139.6927, '東京都', '丸ノ内線'], ['品川', 35.6285, 139.7387, '東京都', '山手線', '東海道新幹線'], ['名古屋', 35.1709, 136.8815, '愛知県', '東海道新幹線', '東山線'],
  ['白川', 35.0091, 135.7770, '京都府', '東西線'], ['白川', 37.1260, 140.2140, '福島県', '東北本線'], ['Ｓ駅 100%', 35.0, 139.0, '東京都', 'A_線'], ['north park', 35.001, 139.0, null, 'Loop'], ['North Gate', 35.002, 139.0, null, ''],
  ['境目', 34.0, 135.0, '大阪府', 'い線', 'ろ線'], ['境目北', 34.0 + 80 * M, 135.0, '大阪府', 'ろ線'], ['', 34.5, 135.5, '大阪府', '名無し線'],
];

function seedStations(db) {
  const add = db.prepare("INSERT INTO stations (name, line, prefecture, lat, lon, postal, prev_station, next_station, is_terminal, imported_at) VALUES (?, ?, ?, ?, ?, '1000001', '前', ?, ?, '2026-01-01 00:00:00')");
  for (const [name, lat, lon, prefecture, ...lines] of STATIONS) lines.forEach((line, i) => add.run(name, line, prefecture, lat + (i === 2 ? 5 * M : 0), lon, i ? '次' : null, name === '東京' && i === 0 ? 1 : 0));
}

const spot = (name) => STATIONS.find((station) => station[0] === name).slice(1, 3);
const NAMES = STATIONS.map(([name]) => name);
const MINUTE = 60;

/** 1 つの移動を、時刻 (秒)・位置・速さの点の並びにする。t0 は始めの時刻 */
function makeTrips(random, addPoint) {
  let t = START / 1000;
  const point = (after, [lat, lon], speed, more = {}) => { t += after; addPoint({ at: new Date(t * 1000).toISOString(), lat, lon, speed, ...more }); };
  const near = ([lat, lon], meters) => [lat + (random.next() * 2 - 1) * meters * M, lon + (random.next() * 2 - 1) * meters * M];
  const between = ([a, b], [c, d], part) => [a + (c - a) * part, b + (d - b) * part];
  const stay = (place, minutes, spread = 20) => { for (let i = 0; i < minutes; i++) point(MINUTE, near(place, spread), random.pick([0, 1, 4.99, null])); };
  const ride = (from, to, minutes, speed, dwell = 0) => {
    for (let i = 1; i <= minutes; i++) {
      point(MINUTE, near(between(from, to, i / (minutes + 1)), 100), speed * (0.8 + random.next() * 0.2));
      if (dwell && i % 3 === 0) for (let s = 0; s < dwell; s++) point(50, between(from, to, i / (minutes + 1)), random.pick([0, 2]));
    }
  };
  const walk = (place, minutes) => { for (let i = 0; i < minutes; i++) point(MINUTE, near(place, 300), random.pick([4, 5, 5.5, 6, 18, 24.99])); };

  const kinds = {
    train: () => { const [a, b] = [spot(random.pick(NAMES)), spot(random.pick(NAMES))]; stay(a, 5); ride(a, b, 3 + random.int(25), random.pick([30, 50, 80, 119.5, 150, 285]), random.int(3)); stay(b, 5); },
    transfer: () => { const [a, b, c] = [spot('新宿'), spot('大手町'), spot(random.pick(NAMES))]; stay(a, 3); ride(a, b, 9, 45, 1); stay(b, random.pick([1, 2, 3, 4, 6])); ride(b, c, 12, 90); stay(c, 6); },
    // 地下は点が来ない。入る前と出た後だけ
    subway: () => { const [a, b] = [spot('西新宿'), spot('東京')]; stay(a, 4); point(30, a, 26); point(random.pick([100, 149, 150, 151, 900]), near(b, 30), random.pick([30, 0])); stay(b, random.pick([2, 3, 4, 5])); },
    walkOnly: () => { const a = spot(random.pick(NAMES)); stay(a, 4); walk(a, 20); stay(spot(random.pick(NAMES)), 4); },
    car: () => { const [a, b] = [[36 + random.next(), 139.5], [36 + random.next(), 139.9]]; stay(a, 4); ride(a, b, 15, random.pick([39.9, 55, 100]), 2); stay(random.pick([b, spot('品川')]), 5); },
    edge: () => { // 半径 50m・3 分・速さの境目
      const a = spot('境目'); const off = (meters) => [a[0] + meters * M, a[1]];
      point(MINUTE, off(random.pick([0, 39, 40, 41, 49, 50, 51, 55])), 0); point(10, a, random.pick([24.999, 25])); point(random.pick([179, 180, 181]), a, 25);
      point(1, off(random.pick([0, 40, 49, 51, 60])), random.pick([4.999, 5])); point(random.pick([179, 180, 181]), off(random.pick([0, 45])), random.pick([0, 4.999])); point(180, a, 0);
    },
    broken: () => { // 欠けた・読めない・同じ時刻・別の人
      const [a, b] = [spot('東京'), spot('品川')]; stay(a, 2); ride(a, b, 4, 70);
      addPoint({ at: random.pick([`${new Date(t * 1000).toISOString().slice(0, 10)} いつか`, new Date(t * 1000).toISOString().slice(0, 19).replace('T', ' ')]), lat: b[0], lon: b[1], speed: random.pick([0, 60, null]) });
      point(0, b, 200, { user: 'ほかの人' }); point(0, b, random.pick([0, 80])); point(random.pick([1, 3600]), b, null); stay(b, random.pick([2, 5]));
    },
    neverArrives: () => { const [a, b] = [spot('名古屋'), spot('東京')]; stay(a, 3); ride(a, b, 30, 285); },
  };
  const names = Object.keys(kinds);
  for (let i = 0; i < 400; i++) {
    kinds[random.pick(names)]();
    t += random.int(random.pick([1, 600, 20_000]));
  }
}

export function seed(db) {
  seedStations(db);
  const add = db.prepare("INSERT INTO gps_locations (user_id, device_id, recorded_at, lat, lon, velocity_kmh, place_resolved_at) VALUES (?, 'phone', ?, ?, ?, ?, 1)");
  makeTrips(makeRandom(21), ({ user = 'me', at, lat, lon, speed }) => add.run(user, at, lat, lon, speed));
  const ride = db.prepare('INSERT INTO transit_rides (recorded_at, from_station, to_station, departure_at, segments_json, detected_from_gps) VALUES (?, ?, ?, ?, ?, ?)');
  ride.run('2026-01-06 03:00:00', 'a', 'b', null, '[{"line":"山手線"}]', 0);
  ride.run('2026-01-06 02:00:00', 'c', 'd', '2026-01-07T23:59:00+09:00', '壊れた', 2);
  ride.run('2026-01-05 02:00:00', '', '', '', 'null', 0);
  ride.run('2026-01-05 01:00:00', 'e', 'f', 'x', '', 0);
}

// 三角関数は部品が違うので、最後の桁が揃わないことがある
const roundDistance = (json) => json.replace(/"distance_m":([-\d.e]+)/g, (_, meters) => `"distance_m":${Number(meters).toFixed(6)}`);
const local = (query) => ({ path: `/api/transit/stations/local?${query}`, rewrite: roundDistance });
const search = (name, more = '') => local(`q=${encodeURIComponent(name)}${more}`);
const at = ([lat, lon]) => `&lat=${lat}&lon=${lon}`;
const suggest = (name) => ({ path: `/api/transit/stations?q=${encodeURIComponent(name)}` });
const detect = (since) => ({ method: 'POST', path: `/api/transit/detect${since === undefined ? '' : `?since=${encodeURIComponent(since)}`}` });
const record = (body) => ({ method: 'POST', path: '/api/transit/rides', body });
const rides = (query = '') => ({ path: `/api/transit/rides${query}` });
const remove = (id) => ({ method: 'DELETE', path: `/api/transit/rides/${id}` });
const day = (n) => new Date(START + n * DAY_MS).toISOString();

// 見つけた乗車は同じ秒に記録されるので、秒をまたいだかどうかで並びが変わる。番号の順に直して、全部を比べる
const allRides = { ...rides('?limit=-1'), rewrite: (json) => JSON.stringify(JSON.parse(json).items.toSorted((a, b) => a.id - b.id)) };
const listed = ['', '?limit=200', '?limit=3', '?limit=0', '?limit=-1', '?limit=2.5', '?limit=x', '?limit=1e9'].map(rides);

const searches = [
  local(''), local('q='), search(' 　'), search('新宿'), search(' 新宿 '), search('宿', at(spot('新宿'))), search('東', at(spot('品川'))), search('白川', at([35, 135.7])), search('白川', '&lat=37&lon=140'), search('%', at([35, 139])), search('_', '&lat=35&lon=139&limit=3'),
  search('NORTH', at([35, 139])), search('n', '&lat=&lon='), search('東京', '&lat=x&lon=1'), search('東京', '&lat=35'), search('東京', '&lat=1e999&lon=1'), search('なし', at([1, 2])), search("'"), search('線'),
  ...['0', '1', '2.9', '-5', '', 'abc', '1e9', 'NaN'].map((limit) => search('宿', `${at(spot('東京'))}&limit=${limit}`)),
];

const PLACES = {
  渋谷: { suggestions: [
    { placePrediction: { placeId: 'p1', text: { text: '渋谷駅, 東京' }, structuredFormat: { mainText: { text: '渋谷駅' }, secondaryText: { text: '東京都渋谷区' } } } },
    { placePrediction: { placeId: 'p2', text: { text: '文だけ' } } }, { placePrediction: { placeId: 'p3' } }, { placePrediction: { text: { text: '番号なし' } } }, {}, { placePrediction: { placeId: 'p4', structuredFormat: { mainText: { text: null }, secondaryText: { text: null } } } },
  ] },
  なし: {}, 空: { suggestions: [] }, 変: { suggestions: [null] }, 空の返事: null, 断る: { status: 403, text: `${'鍵が違います。'.repeat(40)}` }, 混む: { status: 503, text: '' }, 壊れた: { text: '{"sugg' },
};
const SUGGESTED = ['', ' 　 ', ...Object.keys(PLACES).filter((name) => name !== '壊れた'), ' 渋谷 '];

// その日の乗車。時差の付いた時刻を、C++ 版はこの PC の日付で、Node 版は UTC の日付で数える
const localDay = ({ departure_at: departed, recorded_at: recorded }, hoursAhead) => {
  const isTime = /^\d{4}-\d\d-\d\dT/.test(departed ?? '');
  if (isTime && !/(Z|[+-]\d\d:\d\d)$/.test(departed)) return departed.slice(0, 10);
  return new Date(Date.parse(isTime ? departed : `${recorded.replace(' ', 'T')}Z`) + hoursAhead * 3_600_000).toISOString().slice(0, 10);
};
const ridesOfDay = (date, hoursAhead = 9) => ({ ...rides(`?date=${date}`), native: ({ status, body }) => status === 200 && JSON.parse(body.replaceAll('<now>', '2000-01-01 00:00:00')).items.every((ride) => localDay(ride, hoursAhead) === date) });

export const setup = async () => {
  const maps = await startMaps(({ body }) => PLACES[body.input] ?? {});
  return {
    ...maps,
    seed: (db) => { seed(db); db.exec("INSERT INTO app_settings (key, value) VALUES ('maps.api_key', 'k&y 1')"); },
    requests: [
      { path: '/api/transit/config' }, ...SUGGESTED.map(suggest), { ...suggest('壊れた'), rewrite: (json) => json.replace(/"error":"[^"]*(\\"[^"]*)*"/, '"error":"<理由>"') },
      ...searches, ...listed,
      // 日付が空の一覧は、記録した秒の順の新しい 50 件。見つける途中で秒をまたぐと、選ばれる 50 件が変わる
      { ...detect(), nextSecond: true }, detect(day(3)), detect(day(9999)), detect(day(3)), detect('2026-01-12'), detect(''), detect(''), detect('いつか'),
      allRides, { ...rides('?limit=1e9'), rewrite: (json) => String(JSON.parse(json).items.length) },
      ...['2026-01-05', '2026-01-06', '2026-01-07', '2026-01-08'].map((date) => ridesOfDay(date)), ...['2026-02-01', 'x', ''].map((date) => rides(`?date=${date}`)),
      remove(5), remove(5), remove(7), remove('x'), remove('1.5'), remove('%31'), detect(''),
      record({ from_station: '東京', to_station: '品川' }),
      record({ from_station: '東京', to_station: '品川', line_name: '山手線', train_type: '各停', departure_at: '2026-03-05T08:00:00+09:00', arrival_at: '2026-03-05T08:11:00+09:00', duration_min: 11.5, fare_yen: 180, transfer_count: 2,
        segments: [{ line: '山手線', 2: 'b', 1: 'a', travel_mode: 'TRANSIT', num_stops: 5 }], from_lat: 35.6, from_lon: 139.7, arrival_lat: 35.5, arrival_lon: 139.6, notes: '混んでいた 😀' }),
      record({ from_station: 1, to_station: 2, fare_yen: '180', duration_min: 'x', transfer_count: null, segments: 'なし', notes: 0 }), record({ from_station: 'a', to_station: 'b', segments: [], notes: '' }), record({ from_station: 'a', to_station: 'b', segments: 0 }),
      record({ from_station: '', to_station: 'b' }), record({ from_station: 'a' }), record({}), record('壊れた'), record('[]'), record('5'), record({ from_station: true, to_station: 'b' }), record({ from_station: 'a', to_station: 'b', fare_yen: {} }),
      ridesOfDay('2026-03-05'), allRides,
    ],
  };
};

/** 位置が 1 つも無いと距離で並べられない。Node 版は名前を言語の順に、C++ 版は文字コードの順に並べる */
const byCodePoint = (name) => (json) => {
  const rank = (item) => [item.name.toLowerCase().startsWith(name) ? 0 : 1, item.is_terminal ? 0 : 1];
  return { ...json, items: json.items.toSorted((a, b) => rank(a)[0] - rank(b)[0] || rank(a)[1] - rank(b)[1] || Buffer.compare(Buffer.from(a.name), Buffer.from(b.name))) };
};
const recent = (minutesAgo) => new Date(Date.now() - minutesAgo * MINUTE * 1000).toISOString();

export const variants = [
  inUtc({ seed, requests: [detect(''), allRides, ridesOfDay('2026-01-06', 0), ridesOfDay('2026-01-07', 0)] }),
  {
    name: 'no-key-no-gps', seed: seedStations,
    requests: [{ path: '/api/transit/config' }, suggest('渋谷'), suggest(''), ...['新宿', '宿', '東', '白川', '線', 'n'].map((name) => ({ ...search(name), intended: byCodePoint(name) })), detect(), rides()],
  },
  {
    // 起動して 30 秒後に、26 時間前からの分が自分で入る
    name: 'by-itself',
    seed: (db) => {
      seedStations(db);
      const add = db.prepare("INSERT INTO gps_locations (user_id, recorded_at, lat, lon, velocity_kmh, place_resolved_at) VALUES ('me', ?, ?, ?, ?, 1)");
      for (const begun of [27 * 60, 25 * 60, 60]) [[0, '東京', 0], [1, '東京', 40], [8, '品川', 60], [9, '品川', 0], [13, '品川', 0]].forEach(([after, name, speed]) => add.run(recent(begun - after), ...spot(name), speed));
    },
    requests: [{ ...rides(), until: (body) => body.items.length > 0, patience: 60_000 }],
  },
];
