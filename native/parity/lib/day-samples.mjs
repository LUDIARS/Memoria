// 日記の材料の種: 1 日の集計が読む表の全部に、決まった日 (DAYS) の前後の行を入れる。日付の境目・時差の付いた時刻・壊れた JSON も混ぜる
import { makeRandom } from './samples.mjs';

/** 2026-03-08 は、アメリカの夏時間が始まる日 (23 時間しかない) */
export const DAYS = ['2026-03-07', '2026-03-08', '2026-03-09'];
const START = Date.parse('2026-03-06T10:00:00Z');
const SPAN_MS = 4 * 86_400_000;

const iso = (ms) => new Date(ms).toISOString();
const sql = (ms) => iso(ms).slice(0, 19).replace('T', ' ');
const FORMS = [sql, sql, sql, iso, (ms) => iso(ms).slice(0, 19) + 'Z', (ms) => iso(ms).slice(0, 16), (ms) => iso(ms + 32_400_000).slice(0, 19) + '+09:00', (ms) => iso(ms).slice(0, 19) + 'z'];
const HOSTS = ['a.test', 'A.test', 'b.test', 'docs.c.test:81', '日本.jp', 'localhost', 'secret.test', ...Array.from({ length: 24 }, (_, i) => `n${i}.test`)];
const LONG = 'とても長い説明 '.repeat(120);

function times(random) {
  const midnights = DAYS.flatMap((day) => ['04:59:59', '05:00:00', '14:59:59', '15:00:00', '23:59:59', '00:00:00'].map((time) => Date.parse(`${day}T${time}Z`)));
  let used = 0;
  // 境目の時刻を 1 度ずつ使ってから、ばらばらの時刻にする
  return () => (used < midnights.length ? midnights[used++] : START + random.next() * SPAN_MS);
}

function seedBrowsing(db, random, rows) {
  const at = times(random);
  const visit = db.prepare("INSERT INTO visit_events (url, domain, title, visited_at, source) VALUES (?, ?, ?, ?, 'browser')");
  const page = db.prepare('INSERT OR IGNORE INTO page_visits (url, title, last_seen_at, visit_count) VALUES (?, ?, ?, 1)');
  for (let i = 0; i < rows; i++) {
    const host = random.pick(HOSTS);
    const url = i % 23 === 0 ? 'chrome://settings/x' : i % 29 === 0 ? 'broken' : i % 31 === 0 ? 'about:blank' : `https://${host}/p/${random.int(rows)}`;
    visit.run(url, i % 17 === 0 ? null : i % 19 === 0 ? '' : host.toLowerCase(), 'x', random.pick(FORMS)(at()));
    if (i % 2 === 0) page.run(url, 'x', random.pick(FORMS)(at()));
  }
  const site = db.prepare("INSERT INTO domain_catalog (domain, title, site_name, description, can_do, kind, status, domain_private) VALUES (?, ?, ?, ?, ?, ?, 'done', ?)");
  site.run('a.test', 'A の題名', 'サイト A', '説明', 'できること', 'news', 0);
  site.run('b.test', '', '', null, null, null, 0);
  site.run('secret.test', 'x', 'x', 'x', 'x', 'x', 1);
}

function seedSaved(db, random, rows) {
  const at = times(random);
  const bookmark = db.prepare("INSERT INTO bookmarks (id, url, title, html_path, summary, status, created_at, updated_at) VALUES (?, ?, ?, 'x.html', ?, 'done', ?, ?)");
  const access = db.prepare('INSERT INTO accesses (bookmark_id, accessed_at) VALUES (?, ?)');
  for (let i = 1; i <= rows; i++) {
    const time = random.pick(FORMS)(at());
    bookmark.run(i, `https://${random.pick(HOSTS)}/b/${i}`, `題名 ${i}`, random.pick([null, '', '要約']), time, time);
    for (let n = random.int(4); n > 0; n--) access.run(1 + random.int(i), random.pick(FORMS)(at()));
  }
  const dig = db.prepare('INSERT INTO dig_sessions (query, status, created_at, result_json, preview_json) VALUES (?, ?, ?, ?, ?)');
  const source = (i) => ({ url: `https://s.test/${i}`, title: `情報源 ${i}`, snippet: random.pick([LONG, '短い', null]), topics: ['x'] });
  const results = [
    { summary: LONG, sources: Array.from({ length: 11 }, (_, i) => source(i)) }, { summary: '要約', sources: [{}, { url: null, title: null }, { url: '', title: 5, snippet: '' }, 'text', 3] },
    { summary: null, sources: null }, { sources: [] }, {}, [], 'text', 0, null,
  ];
  for (let i = 0; i < Math.max(24, rows / 8); i++) dig.run(`調べもの ${i}`, random.pick(['done', 'error', 'pending']), random.pick(FORMS)(at()), i % 11 === 5 ? '{broken' : i % 11 === 6 ? '' : JSON.stringify(results[i % results.length]), null);
}

function seedServer(db) {
  const event = db.prepare('INSERT INTO server_events (type, occurred_at, ended_at, duration_ms, details_json) VALUES (?, ?, ?, ?, ?)');
  const minute = 60_000;
  for (const day of DAYS) {
    const at = Date.parse(`${day}T14:30:00Z`); // 日本では次の日にまたがる
    for (const [type, length] of [['downtime', 45 * minute], ['downtime', 5 * minute], ['downtime', 5 * minute + 1], ['restart', 9 * minute], ['downtime', null]]) {
      event.run(type, iso(at), length === null ? null : iso(at + length), length, random01(length));
    }
  }
}
const random01 = (length) => (length === null ? '{broken' : '{"reason":"x"}');

function seedWalks(db, random, rows) {
  const at = times(random);
  // 場所の名前は調べ終わったことにして、裏の問い合わせを起こさせない
  const fix = db.prepare('INSERT INTO gps_locations (user_id, device_id, recorded_at, lat, lon, accuracy_m, samples_count, place_resolved_at) VALUES (?, ?, ?, ?, ?, ?, ?, 1)');
  for (let i = 0; i < rows; i++) {
    fix.run(i % 13 === 0 ? 'other' : 'me', random.pick(['phone', 'phone', 'watch', null, '']), random.pick([iso, iso, sql, FORMS[6]])(at()),
      35.6595 + random.next() / 50, 139.7005 + random.next() / 50, random.pick([null, 0, 5, 199.5, 200, 800]), random.pick([1, 1, 1, 7, 0]));
  }
}

function seedMeals(db, random, rows) {
  const at = times(random);
  const meal = db.prepare(`INSERT INTO meals (photo_path, eaten_at, description, calories, user_corrected_description, user_corrected_calories, additions_json, nutrients_json, location_label, ai_status, user_note)
    VALUES ('x.jpg', ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)`);
  const additions = [null, '', '[]', '{broken', '{"name":"x"}', JSON.stringify([{ name: 'おにぎり', calories: 180, added_at: '2026-03-07T03:00:00Z' }, { name: '水', calories: null }, { calories: 9 }, null, 'x', { name: 'x', calories: '12' }, { name: '', calories: 0.5 }])];
  const nutrients = [null, '', 'null', '5', '{}', '[]', JSON.stringify({ protein_g: 20.25, fat_g: 10.1, carbs_g: 55, fiber_g: null, sugar_g: '3', sodium_mg: 800, extra: { a: 1 } }), JSON.stringify({ protein_g: 1.005, fat_g: 0 })];
  for (let i = 0; i < rows; i++) {
    meal.run(random.pick([iso, iso, sql, FORMS[6]])(at()), random.pick([null, '', 'カレー', '定食 "A"']), random.pick([null, 0, 512, 700.5]), random.pick([null, null, '', '直した名前']),
      random.pick([null, null, 0, 333]), random.pick(additions), random.pick(nutrients), random.pick([null, '', '食堂']), random.pick(['done', 'error']), random.pick([null, '', 'メモ']));
  }
}

function seedActivity(db, random, rows) {
  const at = times(random);
  const event = db.prepare('INSERT INTO activity_events (kind, occurred_at, source, ref_id, content, metadata_json) VALUES (?, ?, ?, ?, ?, ?)');
  for (let i = 0; i < rows; i++) {
    event.run(random.pick(['git_commit', 'claude_code_prompt', 'codex_prompt', 'task_done']), random.pick([iso, iso, FORMS[6], sql])(at()), random.pick([null, '', 'Memoria', '道具']), `r${i}`,
      random.pick([null, '', '直し\n\n  本文　全角', LONG, 'x'.repeat(300)]), random.pick([null, '', '{broken', '{"n":1.50,"list":[1,null]}', '"text"']));
  }
  const sample = db.prepare('INSERT INTO app_samples (sampled_at, process_name, window_title, sample_interval_sec, input_active) VALUES (?, ?, ?, ?, ?)');
  const app = db.prepare("INSERT INTO applications (process_name, name, kind, status) VALUES (?, ?, ?, 'done')");
  for (let i = 0; i < 26; i++) if (i % 5 !== 0) app.run(`app${i}`, random.pick([null, '', ' 名前つき　', `アプリ ${i}`]), random.pick([null, '', 'work', 'game', 'browser', 'unheard']));
  for (let i = 0; i < rows * 3; i++) sample.run(random.pick([iso, sql])(at()), i < 3 ? `once${i}` : `app${random.int(26)}`, 'x', random.pick([10, 30, 30, 300]), random.pick([0, 1, 1]));
  const played = db.prepare('INSERT INTO steam_activity (sampled_at, appid, name, playtime_forever_min) VALUES (?, ?, ?, ?)');
  DAYS.forEach((day, d) => {
    for (let id = 1; id <= 4; id++) {
      ['01:00:00', '09:30:00', '13:00:00'].forEach((time, n) => played.run(`${day} ${time}`, id, id === 2 ? ' ' : `ゲーム ${id}`, id === 3 ? 500 : d * 100 + n * id * 17));
    }
  });
}

export function seedProfile(db, values = { 'user.age': '30', 'user.sex': ' Male ', 'user.weight_kg': '62.5kg', 'user.height_cm': '171.2', 'user.activity_level': 'Light' }) {
  const insert = db.prepare('INSERT INTO app_settings (key, value) VALUES (?, ?)');
  for (const [key, value] of Object.entries(values)) insert.run(key, value);
}

/** Node 版の集計は app_samples.input_active を読むが、その列を作る所がなく、このままでは必ず失敗する。見比べるために足しておく */
export function addInputColumn(db) {
  db.exec('ALTER TABLE app_samples ADD COLUMN input_active INTEGER');
}

/** size: およその行の数 */
export function seedDays(db, size, seed = 1) {
  addInputColumn(db);
  db.transaction(() => {
    const random = makeRandom(seed);
    seedBrowsing(db, random, size);
    seedSaved(db, random, Math.ceil(size / 4));
    seedServer(db);
    seedWalks(db, random, size);
    seedMeals(db, random, Math.min(60, Math.ceil(size / 10)));
    seedActivity(db, random, size);
  })();
}
