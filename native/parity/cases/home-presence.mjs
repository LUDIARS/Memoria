// 帰宅と出発の知らせ: 設定・決まり・試し送り・古いきっかけの移し替え・時計で動く判定。タスクは偽の Actio、送り先は偽の LINE
import { startLine } from './line.mjs';
import { actioTask, startActioPair } from '../lib/fake-actio.mjs';
import { refusedAs } from '../lib/compare.mjs';
import { saveSettings } from '../lib/fake-llm-api.mjs';

const LINE_TO = `U${'1'.repeat(32)}`;
const HOME = "INSERT INTO work_locations (name, latitude, longitude, is_home, radius_m) VALUES ('学校', 1, 1, 0, 50), ('自宅', 35.123456, 139.654321, 1, 120)";
const fix = (minutesAgo, lat, more = '10') => `INSERT INTO gps_locations (user_id, recorded_at, lat, lon, accuracy_m, place_resolved_at) VALUES ('me', '${new Date(Date.now() - minutesAgo * 60_000).toISOString()}', ${lat}, 139.654321, ${more}, 1)`;

const TASKS = [
  actioTask('milk', { title: '牛乳', category: '買い物', deadline: '2026-01-05' }), actioTask('egg', { title: `卵${'あ'.repeat(100)}`, category: '買い物, memo ,急ぎ', deadline: '2026-01-02T09:00' }), actioTask('later', { title: 'ずっと先', deadline: '2099-01-01' }),
  actioTask('memo', { title: 'メモ', category: 'memo' }), actioTask('doing', { status: 'in_progress', title: '作業中', category: '開発' }), actioTask('goal', { kind: 'goal' }), actioTask('done', { status: 'done', category: '買い物' }),
  ...Array.from({ length: 22 }, (_, i) => actioTask(`many-${i}`, { title: `たくさん ${i}`, category: 'たくさん' })),
];

/** 乱数で付く番号だけを伏せる。通信の失敗の文は部品の違いで変わる */
const UUID = /[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}/g;
const NEAR_NOW = /\d{13}/g;
const mask = (json) => json.replace(UUID, '<uuid>').replace(/("kind":"line","ok":false,"reason":")(?!line へ)[^"]*"/g, '$1<理由>"');
const fixRow = (table, row) => (table === 'app_settings' ? { ...row, value: row.value.replace(UUID, '<uuid>').replace(NEAR_NOW, (ms) => (Math.abs(Date.now() - ms) < 120_000 ? '<now>' : ms)) } : row);

const read = { path: '/api/home-presence', rewrite: mask };
// 形の違う設定と決まりは、C++ 版だけが断る (Node 版は、既定に戻すか、決まりを全部消す)
const isShapeless = (config) => config === null || typeof config !== 'object' || Array.isArray(config);
const put = (body, more) => ({ method: 'PUT', path: '/api/home-presence', body, rewrite: mask, ...more });
const test = (id, more) => ({ method: 'POST', path: `/api/home-presence/rules/${encodeURIComponent(id)}/test`, body: {}, rewrite: mask, ...more });

const line = { kind: 'line' };
const rule = (id, more) => ({ id, name: `決まり ${id}`, event: 'depart', destinations: [line], ...more });
const RULES = [
  rule('shopping', { filter: { categories: ['買い物'], deadline: 'all' } }), rule('due', { event: 'arrive' }), rule('many', { event: 'approach', filter: { categories: ['たくさん'], deadline: 'all' }, message: ' 一言 ' }), rule('none', { filter: { categories: ['無い'] } }),
  rule('hello', { includeTasks: false, event: 'arrive' }), rule('bye', { includeTasks: false }), rule('near', { includeTasks: false, event: 'approach' }), rule('nowhere', { destinations: [] }), rule('off', { enabled: false, includeTasks: false }),
  rule('both', { includeTasks: false, destinations: [{ kind: 'discord', channel: 'task' }, line] }), rule('discord', { includeTasks: false, destinations: [{ kind: 'discord' }] }), rule('日本 語/x', { includeTasks: false, message: '長い'.repeat(300) }), rule('twin', { name: '先' }), rule('twin', { name: '後' }),
];
const ODD_RULES = [
  null, 5, 'x', [], {}, { id: ' 前後 ', name: '  ', enabled: null, event: 'teleport', message: 5, includeTasks: 0, filter: null, sendWhenEmpty: 1, destinations: {} }, { id: 7, name: 'あ'.repeat(100), enabled: false, event: 'approach', message: ` ${'字'.repeat(250)}`, includeTasks: false, sendWhenEmpty: true },
  { id: 'a', filter: { categories: [' 買い物 ', '', 5, '\u3000'], deadline: 'x' }, destinations: [line, line, { kind: 'discord', channel: 'task' }, { kind: 'discord', channel: 'unknown' }, { kind: 'discord', channel: 5 }, { kind: 'slack' }, null, 'line', { kind: 'line', channel: 'x' }] },
  { id: 'b', filter: { categories: [], deadline: 'all' }, destinations: [{ kind: 'discord', channel: 'activity' }] }, { id: 'c', filter: { categories: 'all', deadline: 'due_today_or_overdue' } },
];
const configs = [
  null, {}, [], 'x', { enabled: true }, { enabled: true, nearRadiusM: 10, hysteresisM: 9999, staleMin: '30', cooldownMin: -1 }, { enabled: 'true', nearRadiusM: 299.5, hysteresisM: 0.5, staleMin: 1.5, cooldownMin: 180.4 },
  { nearRadiusM: null, hysteresisM: '', staleMin: [], cooldownMin: true }, { nearRadiusM: 'x', hysteresisM: {}, staleMin: '0x10', cooldownMin: ' 5 ' }, { nearRadiusM: 1e9, staleMin: 1e9 }, { enabled: true, other: 1 },
];
const requests = [
  read, test('shopping', { note: '決まりが無い' }), ...configs.flatMap((config) => [isShapeless(config) ? refusedAs(400, put({ config })) : put({ config }), read]), put({}), put('{'), put('[]'), refusedAs(400, put({ rules: 'x' })), refusedAs(400, put({ rules: null })), put({ rules: ODD_RULES }), read,
  put({ rules: RULES, config: { enabled: false } }), ...RULES.map(({ id }) => test(id)), test('無い'), test('%'), test('shopping', { body: undefined }), test('shopping', { headers: { 'content-type': 'text/plain' }, body: '{}' }),
  { ...read, headers: { origin: 'https://evil.test' } }, { ...read, headers: { 'x-forwarded-for': '10.0.0.1' } }, put('{}', { headers: { 'content-type': 'text/plain' } }), put({ config: {} }, { headers: { 'x-forwarded-for': '10.0.0.1' } }), { ...read, method: 'POST', body: {} }, read,
];

const suite = ({ settings = {}, sql = [], tasks = TASKS, to = LINE_TO, pushes, requests }) => ({
  requests, fixRow, setup: async () => {
    const [lines, actio] = [await startLine(), tasks && await startActioPair({ tasks })];
    return {
      env: lines.env, envs: actio?.envs,
      seed: (db) => {
        saveSettings(db, { 'features.line.channel_access_token': 'dummy-token', 'features.line.to': to, ...settings });
        for (const statement of sql) db.exec(statement);
      },
      check: () => [...lines.check(pushes), ...actio?.check() ?? []],
      stop: async () => { await lines.stop(); await actio?.stop(); },
    };
  },
});
export const { setup } = suite({ requests, sql: [HOME, fix(3, 35.12), fix(1, 35.5, '301'), fix(200, 35)], settings: { 'task.categories.registered': '["買い物",5,"開発"]', 'features.home_presence.state': '{"zone":"near","lastEventAt":{"depart":5,"x":1}}' } });
export { fixRow, requests };

const saved = (name, value, more = {}) => ({ name, ...suite({ requests: [read], ...more, settings: { ...more.settings, ...value } }) });
const gps = (id, more) => ({ id, name: `古い ${id}`, enabled: true, trigger: { type: 'gps', event: 'depart', radius_m: 300 }, filter: { categories: ['買い物'], deadline: 'all' }, channel: 'task', ...more });
const triggers = (list, more) => ({ 'features.discord.notify.triggers': typeof list === 'string' ? list : JSON.stringify(list), ...more });
const KEPT = { id: 't1', trigger: { type: 'time', at: '08:00' }, n: 1.50, more: { b: [1e21, null] } };

function sleep(ms) {
  let from;
  return { path: '/api/uptime', note: `${ms / 1000} 秒待つ`, patience: ms + 20_000, rewrite: () => '', until: () => { from ??= Date.now(); return Date.now() - from > ms; } };
}
const FIRST_LOOK_MS = 22_000; // 判定は起動の 20 秒後
const WATCHING = { 'features.home_presence.config': '{"enabled":true}', 'features.home_presence.rules': JSON.stringify([...RULES, { ...RULES[0], id: 'broken-place', destinations: [{ kind: 'discord' }, line] }]) };
/** 動いているうちに 1 度だけ判定される場面。pushes は LINE へ届くはずの数 */
const watched = (name, pushes, state, sql, more) => ({ name, ...suite({ requests: [sleep(FIRST_LOOK_MS), read], pushes, sql, settings: { ...WATCHING, ...state && { 'features.home_presence.state': JSON.stringify(state) }, ...more } }) });

export const variants = [
  saved('from-weather', { 'weather.fixed_lat': '35.1', 'weather.fixed_lon': '139.1', 'features.home_presence.state': '{"zone":"somewhere"}', 'task.categories.registered': '{' }),
  saved('no-home', { 'weather.fixed_lat': '91', 'weather.fixed_lon': '0', 'features.home_presence.config': '{', 'features.home_presence.rules': '{}' }, { sql: ["INSERT INTO work_locations (name, latitude, longitude, is_home) VALUES ('0', 0, 0, 1), ('家', 35, 139, 1)", "INSERT INTO gps_locations (user_id, recorded_at, lat, lon, place_resolved_at) VALUES ('me', 'いつか', 35, 139, 1), ('other', '2030-01-01', 1, 1, 1)"] }),
  saved('no-radius', { 'features.home_presence.state': '{"zone":"home","lastEventAt":5}' }, { sql: ["INSERT INTO work_locations (name, latitude, longitude, is_home, radius_m) VALUES ('家', 35, 139, 1, -5)", fix(-5, 35)] }),
  { name: 'line-fails', ...suite({ to: LINE_TO.replaceAll('1', '2'), requests: [put({ rules: RULES }), test('bye'), test('both')] }) }, { name: 'line-hangs-up', ...suite({ to: LINE_TO.replaceAll('1', '5'), requests: [put({ rules: RULES }), test('bye')] }) },
  { name: 'line-not-set', ...suite({ to: '', requests: [put({ rules: RULES }), test('bye')] }) }, { name: 'no-actio', ...suite({ tasks: null, requests: [put({ rules: RULES }), test('shopping'), test('bye')] }) },
  saved('triggers', triggers([KEPT, gps('g1'), null, 5, gps('g2', { trigger: { type: 'gps' }, channel: 'unknown', enabled: false }), gps(' ', { channel: 5, filter: undefined, name: undefined }), { trigger: 'gps' }])),
  saved('triggers-off', triggers([gps('g1', { enabled: false })], { 'features.home_presence.config': '{"enabled":false,"nearRadiusM":700}' })),
  saved('triggers-known', triggers([gps('a'), gps('b'), gps('b')], { 'features.home_presence.rules': JSON.stringify([rule('a', { name: '前からある' })]) })), saved('triggers-none', triggers([KEPT])), saved('triggers-broken', triggers('[')), saved('triggers-object', triggers('{"a":1}')),
  saved('triggers-moved', triggers([gps('g1')], { 'features.home_presence.migrated_gps_triggers': '1' })),
  watched('left', 7, { zone: 'home', lastEventAt: { arrive: 5 } }, [HOME, fix(1, 35.2)]), watched('left-again', 0, { zone: 'home', lastEventAt: { depart: Date.now() - 60_000 } }, [HOME, fix(1, 35.2)]), watched('came-home', 2, { zone: 'away', lastEventAt: {} }, [HOME, fix(1, 35.1234)]),
  watched('first-look', 0, null, [HOME, fix(1, 35.2)]), watched('old-fix', 0, { zone: 'home', lastEventAt: {} }, [HOME, fix(16, 35.2)]), watched('came-near', 2, { zone: 'away', lastEventAt: {} }, [HOME, fix(1, 35.13)], { 'features.home_presence.config': '{"enabled":true,"cooldownMin":0}' }),
];
