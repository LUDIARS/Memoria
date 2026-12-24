// 画面: データベース > 天気。天気の相手と LLM は偽物。画面は、決めた場所か GPS の天気を見る (API に lat と lon を書かないと 0, 0 になるため)
import { saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';
import { startWeather } from '../lib/fake-weather.mjs';
import { both, fixRow as withoutScreens, open } from '../lib/screens.mjs';

const PAGE = '/ui/database/weather';
const AUTO = 'lat=auto&lon=auto';
const TODAY = `/api/weather/today?${AUTO}`;
const HOUR_MS = 3_600_000;
// 夜遅くに流しても「今日のこれから」が残るように、今が昼になる時差で動かす
const OFFSET = ((12 - new Date().getUTCHours() + 36) % 24) - 12;
const TZ = `Etc/GMT${OFFSET > 0 ? '-' : '+'}${Math.abs(OFFSET)}`;
const localText = (ms) => new Date(ms + OFFSET * HOUR_MS).toISOString().slice(0, 16);

/** 今日の 0 時から 48 時間。緯度の整数の分が mm×10 の雨になる */
function forecast({ provider, lat }) {
  if (Math.floor(lat) === 9) return { status: 500, text: 'だめ' };
  const midnight = Date.parse(`${localText(Date.now()).slice(0, 10)}T00:00Z`) - OFFSET * HOUR_MS;
  const times = Array.from({ length: 48 }, (_, i) => midnight + i * HOUR_MS);
  const mm = Math.floor(lat) / 10;
  const column = (value) => times.map(() => value);
  if (provider === 'metno') return { properties: { timeseries: times.map((ms) => ({ time: new Date(ms).toISOString(), data: { next_1_hours: { details: { precipitation_amount: mm } } } })) } };
  return {
    latitude: lat, longitude: 139, timezone: 'Asia/Tokyo', current: { time: localText(Date.now()), temperature_2m: 20, precipitation: mm, weather_code: mm > 0 ? 61 : 0 },
    hourly: { time: times.map(localText), temperature_2m: column(20.6), precipitation: column(mm), precipitation_probability: column(mm > 0 ? 60 : 0), weather_code: column(mm > 0 ? 61 : 0) },
    daily: { time: [localText(midnight).slice(0, 10)], weather_code: [mm > 0 ? 61 : 0], temperature_2m_max: [25.5], temperature_2m_min: [-0.4], precipitation_sum: [mm * 24] },
  };
}

const maskIds = (json) => json.replace(/[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}/g, '<uuid>');
const maskTimes = (json) => json.replace(/"fetched_at":(\d+)/g, (found, ms) => (Math.abs(Date.now() - ms) < 300_000 ? '"fetched_at":"<now>"' : found));
function fixRow(table, row) {
  const shown = withoutScreens(table, row);
  return shown && /^(weather|blackbox)_/.test(table) ? JSON.parse(maskIds(maskTimes(JSON.stringify(shown)))) : shown;
}

function seed(db) {
  db.exec(`
    INSERT INTO work_locations (name, latitude, longitude, is_home) VALUES ('自宅 <b>', 5.5, 139, 1);
    INSERT INTO gps_locations (user_id, recorded_at, lat, lon, place_resolved_at) VALUES ('me', '2026-01-02T00:00:00Z', 5.25, 139.5, 1);
  `);
}
const RAINY = { willRain: true, confidence: 0.9, rationale: '予報がそろって雨 <i>', proposedRule: { description: '雨の量', when: { op: 'cmp', feature: 'maxPrecipMm', cmp: '>=', value: 0.1 }, output: { willRain: true }, confidence: 0.8 } };

const get = (path, screen, note) => both('GET', path, undefined, screen, note);
const form = { x: '1' };
const settingsForm = (more) => ({ lat: '', lon: '', openweathermap_api_key: '', weatherapi_api_key: '', ...more });
const config = (lat, lon, screen) => both('PATCH', '/api/weather/config', { lat, lon }, screen);
const verdict = (id, value, screen) => both('POST', `/api/blackbox/decisions/${id}/verdict`, { verdict: value }, { path: `${PAGE}/decisions/${id}`, form: { verdict: value }, shows: ['記録しました'], ...screen });
const briefing = (screen) => get('/api/weather/briefing', { path: `${PAGE}/rain`, form, ...screen });
/** 設定を変えると、画面は新しい場所の予報もすぐに取る。Node 版の画面は、そのための要求を別に送る */
const forced = (screen) => get(`${TODAY}&force=1`, { path: `${PAGE}?open=settings`, ...screen }, '前の画面が続けて送るもの');

const usual = [
  open(PAGE, { shows: ['data-load="/ui/database/weather/today"', '確かめる', '自宅と、その曜日によく行く場所', 'id="weather-review"'], hides: ['判断の確かめ'] }), open(`${PAGE}?open=settings`, { shows: ['OpenWeatherMap (未設定)', 'name="lat" value=""'], hides: ['場所を決めない'] }),
  get(TODAY, { path: `${PAGE}/today`, shows: ['26℃ / 0℃', '12.0 mm', '🌧 降っています', '5.250, 139.500 (いまいる場所)', '21℃', '60%', '🌧'], hides: ['data-load'] }), get(TODAY, { path: `${PAGE}/today`, shows: ['少し前に取った予報'] }), get(`${TODAY}&force=1`, { path: `${PAGE}/refresh`, form, shows: ['いまいる場所'] }),
  briefing({ shows: ['🏠 自宅 &lt;b&gt;', '☔', 'ごろから雨', 'AI の判断', '予報がそろって雨 &lt;i&gt;', '雨の予報あり', '降水確率 60%'] }), briefing(), briefing(), briefing(), briefing({ shows: ['ルールの判断 (確かめ待ち)', '判断の確かめ', 'weather.will_rain', 'value="ng"'] }),
  open(PAGE, { shows: ['判断の確かめ', '/ui/database/weather/decisions/5'] }), verdict(5, 'ok', { hides: ['decisions/5"'] }), verdict(999, 'ng', { status: 404, shows: ['id="failure"'] }), verdict(5, 'x', { status: 400, shows: ['id="failure"'] }),
  get(`/api/weather/ensemble?${AUTO}`, { path: `${PAGE}/ensemble`, form, shows: ['metno', '降水確率', '100%', '0.5 mm', 'class="rainy"', '以上が雨と言えば'] }),
  config(0.5, 10.25, { path: `${PAGE}/settings`, form: settingsForm({ lat: '0.5', lon: '10.25' }), shows: ['保存しました'] }), forced({ shows: ['name="lat" value="0.5"', '場所を決めない'] }), get(TODAY, { path: `${PAGE}/today`, shows: ['0.500, 10.250', '今日は雨なし', '☀️'] }),
  both('PATCH', '/api/weather/sources', { weatherapi_api_key: 'dummy' }, { path: `${PAGE}/settings`, form: settingsForm({ weatherapi_api_key: ' dummy ' }) }), forced({ shows: ['WeatherAPI.com (設定済み)', 'OpenWeatherMap (未設定)'], hides: ['dummy'] }),
  open(`${PAGE}/settings`, { form: settingsForm({ lat: '1' }), status: 400, shows: ['緯度と経度の両方を数で入れてください'] }), open(`${PAGE}/settings`, { form: settingsForm(), status: 400, shows: ['変えたところがありません'] }), config(91, 0, { path: `${PAGE}/settings`, form: settingsForm({ lat: '91', lon: '0' }), status: 400, shows: ['id="failure"'] }),
  config(9.5, 1, { path: `${PAGE}/settings`, form: settingsForm({ lat: '9.5', lon: '1' }) }), forced(), get(`${TODAY}&force=1`, { path: `${PAGE}/refresh`, form, shows: ['class="failure"', 'fetch failed'] }),
  config(null, null, { path: `${PAGE}/settings/clear`, form, shows: ['GPS の場所を使うようにしました'] }), forced({ hides: ['場所を決めない'] }),
];

const scenario = (requests, { seed: rows = seed, settings = {} } = {}) => async () => {
  const [weather, llm] = [await startWeather(forecast), await startFakeApi({ replyTo: () => JSON.stringify(RAINY) })];
  return {
    env: { ...weather.env, TZ }, requests, fixRow, check: () => [...weather.check(), ...llm.unpaired()],
    seed: (db) => { rows(db); saveSettings(db, { 'llm.weather_rain_verify.provider': 'gamma', 'llm.weather_likely_place.provider': 'gamma', 'llm.gamma.base_url': `${llm.base}/custom`, 'llm.gamma.model': 'm', 'features.weather.rain_alert.enabled': '0', ...settings }); },
    stop: async () => { llm.close(); await weather.stop(); },
  };
};
export const setup = scenario(usual);
const refusedTwice = (status, text) => [get(TODAY, { path: `${PAGE}/today`, shows: [text] }), get(`/api/weather/ensemble?${AUTO}`, { path: `${PAGE}/ensemble`, form, status, shows: ['id="failure"', text] })];
export const variants = [
  { name: 'nowhere', setup: scenario([...refusedTwice(400, 'どこの天気を見るかが決まっていません'), briefing({ shows: ['確かめる場所がありません'] })], { seed: () => {} }) },
  { name: 'off', setup: scenario([...refusedTwice(404, '天気の機能が切られています'), briefing({ status: 404 })], { settings: { 'features.weather.enabled': '0' } }) },
];
