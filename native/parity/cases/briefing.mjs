// 定期ブリーフィング: 節ごとの材料と文、Hora への送り方。相手は偽物で、聞かれるたびに違う返事をする
import { actioTask, startActioPair } from '../lib/fake-actio.mjs';
import { saveSettings } from '../lib/fake-llm-api.mjs';
import { startOpenData, startOpenDataPair } from '../lib/fake-open-data.mjs';
import { makeRandom, sqlTime } from '../lib/samples.mjs';

const HOUR_MS = 3_600_000;
const inTokyo = (ms) => new Date(ms + 9 * HOUR_MS).toISOString();
const failed = (status) => ({ status, text: 'だめ' });
const raw = (text) => ({ text });
const random = makeRandom(8);
const maybe = (value) => (random.int(5) === 0 ? null : value);

const delay = (name, company = 'JR東日本') => ({ name, company, lastupdate_gmt: 5 });
const trains = [
  [], [delay('山手線'), delay('東横線', '東急電鉄'), delay('関係の無い線')], [delay('ＪＲ 山手 線'), delay('')], [delay('線'), delay('山手'), delay('中央線快速')], failed(503), failed(404), raw('{"a":1}'), raw('null'), raw('<html>'), 'hang up', raw(''),
];

const quake = (hoursAgo, maxScale, hypocenter, more) => [{ code: 551, earthquake: { time: inTokyo(Date.now() - hoursAgo * HOUR_MS).slice(0, 19).replace('T', ' ').replaceAll('-', '/'), maxScale, hypocenter, ...more } }];
const quakes = [
  [], quake(1, 45, { name: '千葉県北西部', magnitude: 5 }), quake(11.9, 30, { name: '', magnitude: 4.25 }), quake(12.1, 70, { name: '遠い昔' }), quake(2, 29, { name: '小さい' }), quake(3, 46, { magnitude: -1 }), quake(3, 70), quake(-1, 60, { name: '先の時刻', magnitude: '6' }),
  quake(1, undefined, {}), quake(1, 50, {}, { time: '2026/1/2 03:04:05' }), quake(1, 50, {}, { time: `  ${quake(1, 50)[0].earthquake.time}　` }), quake(1, 50, {}, { time: '' }), quake(1, 50, {}, { time: '2026/13/40 03:04:05' }), [{}], failed(500), raw('null'), raw('x'), 'hang up',
];

const warned = (...codes) => ({ areaTypes: [{ areas: [{ warnings: codes.slice(0, 2) }, {}] }, {}, { areas: [{ warnings: codes.slice(2) }] }] });
const code = (value, status = '発表') => ({ code: value, status });
const warnings = [
  warned(), warned(code('14'), code('15'), code('14'), code('33', '継続')), warned(code('03', '解除'), code('00'), code('99'), code(''), { status: '発表' }, code('10', '発表警報・注意報はなし'), { code: '21' }), {}, { areaTypes: null },
  warned(...['02', '03', '04', '05', '06', '07', '08', '10', '12', '13', '14', '15', '16', '17', '18', '19', '20', '21', '22', '23', '24', '25', '26', '32', '33', '35', '36', '37'].map((value) => code(value))), failed(404), failed(500), raw('null'), 'hang up',
];

const air = [
  ...Array.from({ length: 24 }, () => ({ current: {
    pm2_5: maybe(random.int(900) / 10), european_aqi: maybe(random.pick([0, 20, 20.5, 40, 60, 80, 100, 100.4, 250])), uv_index: maybe(random.pick([0, 2.95, 3, 5.99, 6, 7.25, 8, 10.95, 11, 12.05])),
    grass_pollen: random.int(3) ? null : 1.5, birch_pollen: random.int(3) ? null : 0, ragweed_pollen: random.int(3) ? undefined : 2.4,
  } })), { current: {} }, {}, { current: null }, failed(429), raw('null'), raw('{'), 'hang up',
];

const hours = (from, count) => Array.from({ length: count }, (_, i) => inTokyo((Math.floor(Date.now() / HOUR_MS) + from + i) * HOUR_MS).slice(0, 16));
const forecast = (from, count, more) => ({
  timezone: 'Asia/Tokyo', current: { time: 'x', temperature_2m: random.int(800) / 10 - 30, precipitation: random.pick([0, 0.05, 0.25, 1.35, 12]), weather_code: random.pick([0, 1, 2, 3, 45, 53, 61, 73, 81, 96, 7]) },
  hourly: {
    time: hours(from, count), temperature_2m: hours(from, count).map(() => maybe(random.int(800) / 10 - 40)), precipitation: [], precipitation_probability: hours(from, count).map(() => maybe(random.int(101))),
    weather_code: hours(from, count).map(() => maybe(random.pick([0, 1, 2, 3, 48, 55, 65, 75, 82, 95, 100]))),
  }, ...more,
});
const weather = [
  ...Array.from({ length: 20 }, (_, i) => forecast(-i, 48)), forecast(-1, 2), forecast(-10, 5), forecast(0, 0), {}, forecast(0, 5, { current: null }), forecast(0, 5, { current: { precipitation: 0 } }), forecast(0, 5, { current: { temperature_2m: 1 } }),
  forecast(0, 5, { hourly: { time: [...hours(0, 1), 'いつか', '', ...hours(1, 3)] } }), failed(503), raw('null'), 'hang up',
];

const LINES = { 'briefing.train.lines': ' 山手線 ,, 中央線　快速,' };
const FULL = { ...LINES, 'weather.fixed_lat': '35.5', 'weather.fixed_lon': '139.25', 'briefing.disaster.jma_area_code': ' 130000 ' };

/** 通信と JSON の失敗の文は部品の違いで変わる。相手の状態を書いたものは同じ。Node 版は、長さで切った題名の終わりに絵文字の片割れを残す */
const maskReasons = (json) => json
  .replace(/(ブリーフィング(?:\*\*)?)（\d\d:\d\d）/g, '$1（<HH:MM>）')
  .replaceAll('\\ud83d', '')
  .replace(/(⚠️ (?:取得失敗|天気の取得に失敗しました|気象警報の取得失敗))（(?!train delay: |air-quality: |open-meteo: \d|jma: \d|Actio)(?:(?!）[\\"]).)*）/g, '$1（<理由>）');
const preview = { path: '/api/briefing/preview', rewrite: maskReasons };
const test = { method: 'POST', path: '/api/briefing/test' };

const day = (date) => new Date(date).toISOString();
const TASKS = [
  actioTask('a', { title: `長い題名😀${'あ'.repeat(60)}` }), actioTask('b', { status: 'in_progress', title: `${'x'.repeat(49)}😀` }), ...Array.from({ length: 25 }, (_, i) => actioTask(`c${i}`, { deadline: day(Date.UTC(2026, 0, 30 - i)) })), actioTask('goal', { kind: 'goal' }), actioTask('done', { status: 'done' }),
];

function seedNews(db) {
  db.exec("INSERT INTO rss_feeds (id, url, title, enabled) VALUES (1, 'a', '新聞', 0), (2, 'b', NULL, 0), (3, 'c', '', 0)");
  const add = db.prepare("INSERT INTO rss_articles (feed_id, guid, url, title, fetched_at) VALUES (?, ?, 'x', ?, ?)");
  [[1, 5], [2, 20], [3, 5], [1, 28], [1, 33], [2, 58], [1, 62], [1, 300], [3, -5], ...Array.from({ length: 6 }, () => [1, 10])].forEach(([feed, minutes], i) => add.run(feed, `g${i}`, `記事 ${i} "引用"`, sqlTime(Date.now() - minutes * 60_000)));
}

// Hora の番地は設定に入るので、両方の本体が同じ相手へ送る。返事は 2 つずつ同じ
const HORA_ANSWERS = [{}, failed(500), 'hang up'].flatMap((answer) => [answer, answer]);

/** 雨の知らせ (起動の 15 秒後) が聞いた時刻 */
const fixRow = (table, row) => (table === 'weather_snapshots' && Math.abs(Date.now() - row.fetched_at) < 120_000 ? { ...row, fetched_at: '<now>' } : row);

/** posts は、Hora へ送るはずの回数 (片方の本体で) */
const suite = ({ settings = {}, tasks = TASKS, requests, seed, posts = 0, answers = { trains, quakes, warnings, air, weather } }) => ({
  requests, fixRow, setup: async () => {
    const [open, hora, actio] = [await startOpenDataPair(answers), await startOpenData({ hora: HORA_ANSWERS }), tasks && await startActioPair({ tasks })];
    return {
      envs: open.envs.map((env, side) => ({ ...env, ...actio?.envs[side] })),
      seed: (db) => { saveSettings(db, { 'briefing.hora.url': ` ${hora.base}/hora/say `, ...settings }); seedNews(db); seed?.(db); },
      check: () => {
        const bodies = hora.calls.map((call) => JSON.stringify(call));
        const isPaired = bodies.every((body) => bodies.filter((other) => other === body).length % 2 === 0);
        return [...open.check(), ...actio?.check() ?? [], ...isPaired && bodies.length === posts * 2 ? [] : [`Hora に届いたもの: ${bodies.join('\n')}`]];
      },
      stop: async () => { await open.stop(); await hora.stop(); await actio?.stop(); },
    };
  },
});
const times = (count, request) => Array.from({ length: count }, () => request);

/** 時刻の来る仕事を待つ */
function sleep(ms) {
  let from;
  return { path: '/api/uptime', note: `${ms / 1000} 秒待つ`, patience: ms + 20_000, rewrite: () => '', until: () => { from ??= Date.now(); return Date.now() - from > ms; } };
}
const FIRST_RUN_MS = 52_000; // 送るのは起動の 50 秒後

export { fixRow };
export const { requests, setup } = suite({ settings: FULL, requests: [...times(45, preview), { ...test, body: {} }, { ...test, path: '/api/briefing/test', headers: { origin: 'https://evil.test' } }, { ...preview, method: 'POST' }] });
const SPEAKING = { 'briefing.hora.enabled': '1', 'briefing.active_start_hour': '0', 'briefing.active_end_hour': '99' };
const off = (...names) => Object.fromEntries(names.map((name) => [`briefing.section.${name}`, 'off']));
export const variants = [
  { name: 'nothing-set', ...suite({ requests: times(3, preview), tasks: [] }) },
  { name: 'no-actio', ...suite({ requests: [preview], tasks: null }) },
  { name: 'from-gps', ...suite({ requests: times(2, preview), tasks: [TASKS[1]], settings: { 'weather.fixed_lat': '0', 'weather.fixed_lon': '0', 'briefing.news_window_minutes': '60', 'briefing.interval_minutes': '7' },
    seed: (db) => db.exec("INSERT INTO gps_locations (user_id, recorded_at, lat, lon, place_resolved_at) VALUES ('me', '2026-01-01', 7.5, 8, 1), ('me', '2026-01-02', -6.123456789, 1e-7, 1)") }) },
  ...[{ 'briefing.interval_minutes': '1', 'briefing.disaster.eq_min_scale': '44.6' }, { 'briefing.interval_minutes': '61.5', 'briefing.disaster.eq_min_scale': '31' }, { 'briefing.interval_minutes': 'x', 'briefing.news_window_minutes': '' }, { 'briefing.news_window_minutes': '1e9' }, { 'briefing.train.lines': ' , ' }]
    .map((more, i) => ({ name: `settings-${i + 1}`, ...suite({ requests: times(4, preview), tasks: [], settings: more }) })),
  { name: 'long-text', ...suite({ requests: [preview], settings: off('train', 'weather', 'environment', 'disaster'), seed: (db) => {
    const add = db.prepare("INSERT INTO rss_articles (feed_id, guid, url, title, fetched_at) VALUES (1, ?, 'x', ?, datetime('now'))");
    [900, 990, 1899, 1900, 2500, 3, 1000, 899].forEach((length, i) => add.run(`long-${i}`, `${i}\n\n${'字😀'.repeat(length / 3)}`));
  } }) },
  { name: 'some-sections', ...suite({ requests: [preview, test], settings: { ...FULL, ...off('train', 'environment', 'tasks') } }) },
  { name: 'to-hora', ...suite({ requests: [test, test, test], settings: { ...SPEAKING, ...off('train', 'weather', 'environment', 'disaster'), 'briefing.enabled': '0' }, posts: 3 }) },
  { name: 'hora-off', ...suite({ requests: [test], settings: { 'briefing.hora.enabled': '1', 'briefing.hora.url': ' ' } }) },
  { name: 'scheduled', ...suite({ requests: [sleep(FIRST_RUN_MS), preview], settings: { ...FULL, ...SPEAKING }, posts: 1 }) },
  { name: 'no-sections', ...suite({ requests: [preview, test], settings: { ...FULL, ...off('train', 'weather', 'news', 'tasks', 'environment', 'disaster') } }) },
];
