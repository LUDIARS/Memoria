// 天気: 予報のカード、いくつもの予報の突き合わせ、行きそうな場所、雨のまとめ、雨の知らせ (/api/weather)。相手と LLM は偽物
import { condition } from './blackbox.mjs';
import { saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';
import { startWeather } from '../lib/fake-weather.mjs';
import { daysAgo, makeRandom } from '../lib/samples.mjs';

const HOUR_MS = 3_600_000;
const TOKYO = 9;
const CODES = [0, 1, 2, 3, 45, 48, 50, 51, 57, 58, 61, 67, 68, 71, 77, 79, 80, 82, 83, 85, 86, 94, 95, 96, 99, 100, 7.5];
/** この PC の時間帯での "2026-01-02T03:04" */
const localText = (ms, offset) => new Date(ms + offset * HOUR_MS).toISOString().slice(0, 16);
const midnight = (offset) => Date.parse(`${localText(Date.now(), offset).slice(0, 10)}T00:00Z`) - offset * HOUR_MS;
const hashOf = (text) => [...text].reduce((hash, char) => (Math.imul(hash, 31) + char.charCodeAt(0)) | 0, 7);

const hoursOf = (offset, count = 48) => Array.from({ length: count }, (_, i) => midnight(offset) + i * HOUR_MS);
const maybe = (random, value) => (random.int(12) === 0 ? null : value);
const amount = (random) => random.pick([0, 0, 0, 0.05, 0.1, 0.1, 0.49, 0.5, 1.25, 12.3, -1]);
const chance = (random) => random.pick([0, 5, 30, 49, 50, 51, 80, 100, 33.3]);

function openMeteo(random, offset) {
  const times = hoursOf(offset);
  const column = (make) => times.map(() => maybe(random, make(random)));
  const days = [0, 24].map((hours) => localText(midnight(offset) + hours * HOUR_MS, offset).slice(0, 10));
  return {
    latitude: 1, longitude: 2, timezone: 'Asia/Tokyo', elevation: 5,
    current: { time: localText(Date.now(), offset), interval: 900, temperature_2m: 21.4, precipitation: random.pick([0, 0, 0.09, 0.1, 3.25]), weather_code: random.pick(CODES) },
    hourly: { time: times.map((ms) => localText(ms, offset)), temperature_2m: column(() => random.int(300) / 10), precipitation: column(amount), precipitation_probability: column(chance), weather_code: column(() => random.pick(CODES)) },
    daily: { time: days, weather_code: days.map(() => random.pick(CODES)), temperature_2m_max: [25.5, null], temperature_2m_min: [-0.4, 3], precipitation_sum: [random.pick([0, 1.2]), 0], sunrise: ['a', 'b'], sunset: ['c'] },
  };
}
const metno = (random, offset) => ({ properties: { timeseries: [
  ...hoursOf(offset, 40).map((ms) => ({
    time: new Date(ms + random.pick([0, 0, 25 * 60_000])).toISOString().replace('.000', ''),
    data: { instant: {}, next_1_hours: { summary: { symbol_code: random.pick(['cloudy', 'lightrain', 'sleet', 'heavyrainandthunder', 'drizzle', 'snow', undefined]) }, details: { precipitation_amount: maybe(random, amount(random)), ...random.int(2) && { probability_of_precipitation: chance(random) } } } },
  })),
  { time: 'いつか', data: { next_6_hours: {} } }, { time: 'x' }, { time: 'x', data: {} }, { time: new Date(midnight(offset) + 41 * HOUR_MS).toISOString(), data: { next_1_hours: {} } },
] } });
const openWeatherMap = (random, offset) => ({ list: hoursOf(offset, 40).filter((_, i) => i % 3 === 0).map((ms) => ({
  dt: ms / 1000, ...random.int(4) && { pop: random.pick([0, 0.005, 0.285, 0.575, 1]) }, ...random.int(2) && { rain: random.pick([{ '3h': 0.1 }, { '3h': 0.05 }, {}, { '3h': 4 }]) },
  ...random.int(6) && { weather: random.pick([[{ id: 199 }], [{ id: 200 }], [{ id: 599 }], [{ id: 600 }], [{ id: 800, description: 'clear' }], [], [{}]]) },
})) });
const weatherApi = (random, offset) => ({ forecast: { forecastday: [0, 1, 2].map((day) => (day === 2 ? {} : { hour: hoursOf(offset).slice(day * 24, day * 24 + 24).map((ms) => ({
  time: localText(ms, offset).replace('T', ' '), will_it_rain: random.int(2), chance_of_rain: maybe(random, chance(random)), precip_mm: maybe(random, amount(random)), condition: { text: 'x' },
})) })) } });
const MAKERS = { 'open-meteo': openMeteo, metno, openweathermap: openWeatherMap, weatherapi: weatherApi };

/** 予報のカードの相手の、変わった返事。緯度で選ぶ */
const ODD_FORECASTS = {
  10: { status: 500, text: 'だめ' }, 11: { status: 404, text: '{}' }, 12: { text: 'null' }, 13: { text: '{}' }, 14: { text: '5' }, 15: { text: '{' }, 16: { text: '[]' }, 17: { status: 429, text: '{"reason":"多すぎる"}' },
  18: (full) => ({ ...full, current: undefined, timezone: '' }), 19: (full) => ({ ...full, daily: { ...full.daily, time: ['2020-01-01'] } }), 20: (full) => ({ ...full, current: { time: 'x', weather_code: null } , daily: {} }),
  21: (full) => ({ ...full, hourly: { time: full.hourly.time } }), 22: (full) => ({ ...full, daily: { time: full.daily.time } }), 23: (full) => ({ ...full, current: { precipitation: null, weather_code: 0 }, hourly: { ...full.hourly, time: ['x', null, '2020-01-01T00:00', ...full.hourly.time] } }),
  24: (full) => ({ ...full, daily: { ...full.daily, weather_code: [null], temperature_2m_max: [] }, current: null }), 25: { status: 204, text: '' }, 26: { text: '{"hourly":{"time":[5]},"daily":null}' }, 27: { status: 503, text: '' },
};
/** 場所の緯度の整数の分が 40 以上なら、その量の雨がいつも降る (雨の判断を決まったものにする)。90 の台は、相手が次々に失敗する */
const steady = (provider, offset, mm) => {
  const [times, rainy] = [hoursOf(offset), mm >= 0.1];
  return {
    'open-meteo': { hourly: { time: times.map((ms) => localText(ms, offset)), precipitation: times.map(() => mm), precipitation_probability: times.map(() => 60), weather_code: times.map(() => (rainy ? 61 : 0)) } },
    metno: { properties: { timeseries: times.map((ms) => ({ time: new Date(ms).toISOString(), data: { next_1_hours: { details: { precipitation_amount: mm } } } })) } },
  }[provider] ?? {};
};
const failing = { 'open-meteo': { status: 500, text: '' }, metno: { status: 403, text: 'no UA' }, openweathermap: { status: 401, text: '{}' }, weatherapi: { text: 'null' } };

const answering = (offset) => ({ provider, path, query, lat, lon }) => {
  const isCard = query.has('daily');
  const scene = Math.floor(Math.abs(lat));
  if (isCard && ODD_FORECASTS[scene]) {
    const odd = ODD_FORECASTS[scene];
    return typeof odd === 'function' ? odd(openMeteo(makeRandom(scene), offset)) : odd;
  }
  if (scene === 90) return failing[provider];
  if (scene >= 40) return steady(provider, offset, Math.round((scene - 40) * 10) / 100);
  return MAKERS[provider](makeRandom(hashOf(`${provider}${path}${query.get('models')}${lat},${lon}`)), offset);
};

/** 雨の判断への返事を、場所の名前で決める。maxPrecipMm は場所ごとに違うので、候補のルールは場所ごとに育つ */
const at = (mm) => ({ op: 'cmp', feature: 'maxPrecipMm', cmp: '==', value: mm });
const rule = (when, more) => ({ description: 'ルール', when, ...more });
const RAIN_REPLIES = {
  '自宅': { willRain: true, confidence: 0.9, rationale: '降る', proposedRule: rule(at(0.5), { description: '自宅は雨', output: { willRain: true }, confidence: 0.8 }) },
  '学校': { willRain: false, confidence: 0.65, rationale: '降らない', proposedRule: rule({ op: 'and', clauses: [at(1), { op: 'not', clause: { op: 'in', feature: 'month', values: [0, '1'] } }, { op: 'or', clauses: [at(1), { op: 'cmp', feature: 'sources', cmp: '>', value: 0 }] }] }) },
  '海': { willRain: true, rationale: 5, confidence: 'x', proposedRule: { when: at(1.5), output: null, confidence: 'x', description: 7 } },
  '山': '前置き {"willRain": "はい", "proposedRule": {"when": {"op": "xor"}}} 後書き',
  '店': 'JSON ではない返事', '駅': '', '橋': '{"willRain": true, "proposedRule": [1]} }', '寺': { willRain: true, rationale: '手本が違う', proposedRule: rule(at(4), { output: { willRain: false } }) },
  '城': { willRain: true, proposedRule: rule({ op: 'cmp', feature: 'toofar', cmp: '=', value: 1 }) }, '港': '```json\n{"willRain":false,"confidence":1,"rationale":"改行\\nあり"}\n```',
};
const replyTo = (names) => (prompt) => {
  if (prompt.includes('対象曜日: ')) return JSON.stringify({ names, confidence: 0.6, rationale: 'いつも行く', proposedRule: rule({ op: 'cmp', feature: 'dow', cmp: '>=', value: 0 }, { output: { names: names.filter((name) => typeof name === 'string') } }) });
  const reply = RAIN_REPLIES[prompt.match(/場所「(.*?)」/)[1]] ?? '';
  return typeof reply === 'string' ? reply : JSON.stringify(reply);
};

const PLACES = [['自宅', 45, 1], ['学校', 50, 0], ['海', 55, 0], ['山', 60, 0], ['店', 65, 0], ['駅', 70, 0], ['橋', 75, 0], ['寺', 80, 0], ['城', 90.5, 0], ['港', 40, 0], ['近くの店', 65.0005, 0], ['学校', 51, 0]];
function seedPlaces(db) {
  const place = db.prepare('INSERT INTO work_locations (name, latitude, longitude, is_home, radius_m) VALUES (?, ?, 139.5, ?, ?)');
  PLACES.forEach(([name, lat, home], i) => place.run(name, lat, home, [null, 0, 150, -5][i % 4]));
  db.exec("INSERT INTO work_locations (name, latitude, longitude) VALUES ('場所の無い所', NULL, 5)");
  const random = makeRandom(5);
  const fix = db.prepare("INSERT INTO gps_locations (user_id, device_id, recorded_at, lat, lon, place_resolved_at) VALUES ('me', 'p', ?, ?, 139.5, 1)");
  for (let i = 0; i < 3000; i++) {
    const time = new Date(daysAgo(random.next() * 95)).toISOString();
    fix.run(random.pick([time, time, time.slice(0, 19).replace('T', ' '), `${time.slice(0, 10)} いつか`]), random.pick(PLACES)[1] + random.pick([0, 0, 100, 149, 151, 199, 201, 400]) / 111_194.9, );
  }
}

const maskReason = (json) => json.replace(/"((?:fetch|ensemble|briefing) failed: )(?!open-meteo)(?:\\.|[^"\\])*"/g, '"$1<理由>"')
  // 通信と JSON の失敗の文は部品の違いで変わる。相手の状態を書いたものは同じ
  .replace(/("ok":false,"error":")(?!open-meteo\(|met\.no: |openweathermap: |weatherapi: )(?:\\.|[^"\\])*"/g, '$1<理由>"');
const maskFetchedAt = (json) => json.replace(/"fetched_at":(\d+)/g, (found, ms) => (Math.abs(Date.now() - ms) < 120_000 ? '"fetched_at":"<now>"' : found));
const maskIds = (json) => json.replace(/[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}/g, '<uuid>');
const rewrite = (json) => maskIds(maskFetchedAt(maskReason(json)));
const fixRow = (table, row) => {
  if (!table.startsWith('weather_') && !table.startsWith('blackbox_')) return row;
  return JSON.parse(maskIds(maskFetchedAt(JSON.stringify({ ...row, sources_json: undefined, sources: row.sources_json && maskReason(row.sources_json) }))));
};
const get = (path, note) => ({ path: `/api/weather/${path}`, note, rewrite });
const change = (method, path, body) => ({ method, path: `/api/weather/${path}`, body, rewrite });
const patchConfig = (body) => [change('PATCH', 'config', body), get('config')];
const patchSources = (body) => [change('PATCH', 'sources', body), get('sources')];

const cards = [
  get('latest'), get('snapshot/2026-01-02'), get('today', '場所を書かない'), get('ensemble', '場所を書かない'), get('today?lat=0&lon=0'), get('today', '取ってあったもの'), ...Object.keys(ODD_FORECASTS).flatMap((lat) => [get(`today?force=1&lat=${lat}.5&lon=-7`), get('today'), get('latest')]),
  ...Array.from({ length: 30 }, (_, i) => get(`forecast?lat=${i / 4}&lon=${i}`)), get('today?force=1&lat=1.25'), get('today?force=1&lat=&lon=3'), get('forecast'), get('forecast?lat=1'), get('forecast?lon=1'), get('forecast?lat=0&lon=0'), get('forecast?lat=x&lon=1'), get('forecast?lat=1&lon=Infinity'), get('forecast?lat=1e-7&lon=%2B0x10'), get('forecast?lat=1&lat=2&lon=3'),
  get('today?force=1&lat=x&lon=1', '固定も GPS も無い'), get('ensemble?lat=x'), ...['2026-1-02', 'x', '2026-01-02x', '9999-99-99'].map((date) => get(`snapshot/${date}`)),
  ...[{}, [], { lat: 'x' }, { lat: 91 }, { lat: -90, lon: 180 }, { lon: -180.1 }, { lat: null }, { lon: '' }, { lat: ' 35.5 ', lon: true }, { lat: [], lon: [7] }, { lat: 0, lon: 0 }, { lat: 5, lon: {} }, { lat: '1e1', lon: '0x20' }].flatMap(patchConfig),
  change('PATCH', 'config', '{'), get('today?force=1&lat=x', '固定の場所'), get('today?force=1', '固定の場所'), get('ensemble', '固定の場所'), get('ensemble?lat=x&label=%E5%9B%BA%E5%AE%9A'),
];
const settings = [
  get('sources'), ...[{}, [], { enabled: 'x' }, { enabled: [] }, { enabled: ['metno', 'x', 5, 'openweathermap', 'metno'] }, { agreement_threshold: 1.5 }, { agreement_threshold: -3 }, { agreement_threshold: '1' }, { agreement_threshold: 1 / 3 }, { briefing_hour: 6.5 }, { briefing_hour: 99 }, { briefing_hour: -2 },
    { briefing_hour: 5, briefing_enabled: false, notify_when_clear: true }, { briefing_enabled: 'true', notify_when_clear: 0 }, { openweathermap_api_key: ' 鍵 &1 ', weatherapi_api_key: 'a!b~c(d)\'e*f' }, { openweathermap_api_key: 5 }].flatMap(patchSources),
  change('PATCH', 'sources', '{'),
];
const ensembles = [
  ...Array.from({ length: 12 }, (_, i) => get(`ensemble?lat=${i + 0.123456789}&lon=${-i / 3}${i % 3 ? `&label=${i % 2 ? '' : 'a%20b'}` : ''}`)), change('PATCH', 'sources', { enabled: ['weatherapi', 'open-meteo-jma', 'openweathermap', 'metno', 'open-meteo-gfs'] }),
  ...Array.from({ length: 12 }, (_, i) => get(`ensemble?lat=${-i}&lon=${i}`)), get('ensemble?lat=90&lon=0', '全部が失敗'), get('ensemble?lat=45&lon=0'), get('ensemble/snapshots'), ...['0', '3', '-1', 'x', '1000', '2.5'].map((limit) => get(`ensemble/snapshots?limit=${limit}`)),
  ...['1', '2', '0', 'x', '1.5', '1e0', '9999'].map((id) => get(`ensemble/snapshot/${id}`)),
];

const suite = ({ offset = TOKYO, names = [], settings: more = {}, seed, requests }) => async () => {
  const [weather, llm] = [await startWeather(answering(offset)), await startFakeApi({ replyTo: replyTo(names) })];
  return {
    env: weather.env, requests, fixRow,
    seed: (db) => {
      saveSettings(db, { ...Object.fromEntries(['weather_rain_verify', 'weather_likely_place'].map((task) => [`llm.${task}.provider`, 'gamma'])), 'llm.gamma.base_url': `${llm.base}/custom`, 'llm.gamma.model': 'm', ...more });
      seed?.(db);
    },
    check: () => [...weather.check(), ...llm.unpaired()],
    stop: async () => { llm.close(); await weather.stop(); },
  };
};

export const setup = suite({ requests: [...cards, ...settings, ...ensembles] });

function seedSnapshots(db) {
  const add = db.prepare('INSERT INTO weather_snapshots (fetched_at, date, lat, lon, current_json, hourly_json, daily_json) VALUES (?, ?, 1.5, 2, ?, ?, ?)');
  const day = (date, code) => JSON.stringify({ time: ['x', date], weather_code: [0, code], temperature_max: [1, 2.5], temperature_min: [], precipitation_sum: [0, 0.1] });
  CODES.forEach((code, i) => { const date = `2026-02-${String(i + 1).padStart(2, '0')}`; add.run(i, date, JSON.stringify({ weather_code: code, precipitation: 0.05 }), '{"time":[]}', day(date, code)); });
  add.run(100, '2026-03-01', null, null, null); add.run(100, '2026-03-02', '{', '{"time":[]}', '{}'); add.run(100, '2026-03-03', '{}', '{}', day('2026-03-03', 1)); add.run(101, '2026-03-04', '{"weather_code":61}', '{}', day('2026-03-04', null)); add.run(99, '2026-03-04', null, null, null);
  add.run(102, '2026-03-05', '', '', day('2026-03-06', 1)); add.run(103, '2026-03-07', '{"precipitation":"0.1"}', '{"time":["x"],"extra":1}', day('2026-03-07', 3));
  db.exec("INSERT INTO weather_ensemble_snapshots (fetched_at, date, lat, lon, label, agreement_threshold, sources_json, hours_json) VALUES (1, 'x', 1, 2, NULL, 0.5, '', '{\"9\":1,\"1\":2}'), (2, 'y', 1, 2, '', 1, '[', '[]')");
}
const savedDays = [...CODES.map((_, i) => `2026-02-${String(i + 1).padStart(2, '0')}`), ...[1, 2, 3, 4, 5, 6, 7].map((day) => `2026-03-0${day}`)];

const rounds = (count, ...requests) => Array.from({ length: count }, () => requests).flat();
const verdict = (id, value) => ({ method: 'POST', path: `/api/blackbox/decisions/${id}/verdict`, body: { verdict: value }, rewrite });
const rules = { path: '/api/blackbox/rules', rewrite };
const use = (id, state) => ({ method: 'POST', path: `/api/blackbox/rules/${id}/toggle`, body: { state }, rewrite });
const pending = { path: '/api/blackbox/decisions?limit=200', rewrite };
const everyPlace = [...new Set(PLACES.filter(([, , home]) => !home).map(([name]) => name))];
/** 候補が試しになり、OK で卒業し、NG で撤回されるまでを通す */
const growing = [
  get('targets'), get('briefing'), rules, pending, ...rounds(4, get('briefing'), rules), ...Array.from({ length: 24 }, (_, i) => verdict(i + 1, i % 5 === 3 ? 'ng' : 'ok')), rules,
  ...rounds(3, get('briefing'), rules), ...Array.from({ length: 50 }, (_, i) => verdict(i + 40, i % 3 ? 'ok' : 'ng')), rules, get('targets'), get('briefing'), rules, ...Array.from({ length: 20 }, (_, i) => verdict(i + 90, 'ng')), rules, get('briefing'), get('targets'), pending,
];

/** 決まった並びの乱数で作ったルールを、全部の状態で入れておく。手で書いた、出力の形の違うものは入れない */
function seedRandomRules(db) {
  seedPlaces(db);
  const random = makeRandom(31);
  const add = db.prepare(`INSERT INTO blackbox_rules (id, domain, description, when_json, output_json, confidence, state, source, approvals, rejections, shadow_agreements, shadow_conflicts, proposals, fingerprint, priority, created_at, updated_at)
    VALUES (?, ?, ?, ?, ?, 0.7, ?, 'llm', ?, ?, ?, 0, 1, ?, ?, ?, '2026-01-01T00:00:00.000Z')`);
  for (let i = 0; i < 400; i++) {
    const isRain = i % 2 === 0;
    const output = isRain ? { willRain: random.int(2) === 1 } : { names: everyPlace.slice(0, random.int(9)) };
    add.run(`rule-${i}`, isRain ? 'weather.will_rain' : 'weather.likely_place', `説明 ${i}`, JSON.stringify(condition(random)), JSON.stringify(output), random.pick(['candidate', 'candidate', 'candidate', 'trial', 'auto', 'retired']),
      random.int(4), random.int(3), random.int(3), `f${i}`, random.int(5), `2026-01-0${1 + random.int(9)}T00:00:00.000Z`);
  }
}
const correcting = Array.from({ length: 12 }, (_, i) => [get('briefing'), get('targets'), ...Array.from({ length: 12 }, (_, j) => verdict(i * 9 + j + 1, (i + j) % 3 === 0 ? 'ok' : 'ng')), rules]).flat();

/** 時差を選んで、今を昼か夜にする */
const zoneAt = (hour) => { const offset = ((hour - new Date().getUTCHours() + 36) % 24) - 12; return { offset, env: { TZ: `Etc/GMT${offset > 0 ? '-' : '+'}${Math.abs(offset)}` } }; };
const [noon, midnightZone] = [zoneAt(12), zoneAt(2)];
const alertSettings = (lat, more) => ({ 'weather.fixed_lat': String(lat), 'weather.fixed_lon': '3', ...more });
const alert = (name, zone, more, requests) => ({ name, env: zone.env, setup: suite({ offset: zone.offset, settings: more, requests }) });
const ALERT_AFTER_MS = 17_000; // 知らせは起動の 15 秒後
function sleepPastAlert() {
  let from;
  return { path: '/api/uptime', note: '雨の知らせの時刻を過ぎるまで待つ', patience: 40_000, rewrite: () => '', until: () => { from ??= Date.now(); return Date.now() - from > ALERT_AFTER_MS; } };
}

export const variants = [
  { name: 'utc', env: { TZ: 'UTC' }, setup: suite({ offset: 0, settings: { 'weather.sources.openweathermap.api_key': 'k', 'weather.sources.weatherapi.api_key': 'w', 'weather.sources.enabled': 'open-meteo-ecmwf, metno ,openweathermap,weatherapi,nothing', 'weather.contact_email': ' me@example.com ' }, requests: [get('today'), ...ensembles, get('briefing', '場所が無い'), get('targets')] }) },
  { name: 'saved', setup: suite({ seed: seedSnapshots, requests: [get('latest'), ...savedDays.map((date) => get(`snapshot/${date}`)), get('ensemble/snapshot/1'), get('ensemble/snapshot/2'), get('ensemble/snapshots')] }) },
  { name: 'growing', setup: suite({ seed: seedPlaces, names: [...everyPlace, 'どこでもない', 5, '自宅'], settings: { workplace_match_radius_m: '200' }, requests: growing }) },
  { name: 'random-rules', setup: suite({ seed: seedRandomRules, names: everyPlace, requests: correcting }) },
  { name: 'odd-rules', setup: suite({ names: everyPlace, seed: (db) => {
    seedPlaces(db);
    const add = db.prepare("INSERT INTO blackbox_rules (id, domain, description, when_json, output_json, state, source, fingerprint, created_at, updated_at) VALUES (?, ?, '手で書いた', '{\"op\":\"not\",\"clause\":{\"op\":\"x\"}}', ?, 'retired', 'manual', ?, 'x', 'x')");
    [['rain', '{}'], ['rain', 'null'], ['rain', '{"willRain":"はい","more":1}'], ['places', '{"names":5}'], ['places', '{}'], ['places', 'null'], ['places', '{"names":["駅",5,"駅","無い所"]}']].forEach(([kind, output], i) => add.run(`${kind}-${i}`, kind === 'rain' ? 'weather.will_rain' : 'weather.likely_place', output, `f${i}`));
  }, requests: ['rain-0', 'rain-1', 'rain-2', 'places-3', 'places-4', 'places-5', 'places-6'].flatMap((id) => [use(id, 'auto'), get('targets'), get('briefing'), use(id, 'trial'), get('targets'), use(id, 'retired')]) }) },
  { name: 'no-llm', setup: suite({ seed: (db) => { seedPlaces(db); db.exec('DELETE FROM work_locations WHERE is_home = 1'); }, settings: { 'llm.gamma.base_url': 'http://127.0.0.1:9', 'weather.agreement_threshold': '1', workplace_match_radius_m: '' }, requests: [get('targets'), get('briefing')] }) },
  { name: 'odd-settings', setup: suite({ seed: (db) => db.exec("INSERT INTO gps_locations (user_id, recorded_at, lat, lon, place_resolved_at) VALUES ('me', '2026-01-01', 7.5, 8, 1), ('me', '2026-01-02', 6.5, 8, 1)"), settings: { 'weather.agreement_threshold': '', 'weather.morning_briefing.hour': 'x', 'weather.morning_briefing.enabled': '0', 'weather.sources.enabled': ' , x', 'weather.fixed_lat': '', 'weather.fixed_lon': 'x', 'weather.sources.weatherapi.api_key': ' ' }, requests: [get('sources'), get('config'), get('today?lat=x', 'GPS の場所'), get('ensemble?lat=x')] }) },
  { name: 'off', setup: suite({ settings: { 'features.weather.enabled': '0', 'features.weather.rain_alert.enabled': 'off' }, requests: ['today', 'forecast?lat=1&lon=1', 'ensemble', 'targets', 'briefing', 'latest', 'config', 'sources'].map((path) => get(path)) }) },
  alert('raining', noon, alertSettings(3), [sleepPastAlert(), get('latest')]), alert('rain-later', noon, alertSettings(23), [sleepPastAlert(), get('latest')]), alert('fine', noon, alertSettings(26), [sleepPastAlert(), get('latest')]), alert('failing', noon, alertSettings(10), [sleepPastAlert()]),
  alert('night', midnightZone, alertSettings(3), [sleepPastAlert()]), alert('sent', noon, alertSettings(3, { 'weather.rain_alert.last_sent_date': localText(Date.now(), noon.offset).slice(0, 10) }), [sleepPastAlert()]),
];
