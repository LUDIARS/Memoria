// 傾向: 分類・保存と閲覧の数・ドメイン・作業時間・言葉・歩いた距離 (GitHub は github-trend.mjs)
import { daysAgo, inUtc, makeRandom, sqlTime } from '../lib/samples.mjs';

const TITLES = [
  'The Rust book について', 'C++23 modules and std.print', '日本語の題名 テスト記事', 'node.js -- v22.1 release', 'ＡＢＣ full width', 'a-b c+d e#f x..y',
  'KELVIN \u212Aelvin \u0130stanbul', '漢字かな カタカナ・ー ゛゜ 々〆', '1abc 2de3 _under foo_bar', '', null, 'ab ab ab', '記事 ページ する', 'Ünïcode naïve café', '龥鿿一 㐀㐁', '😀絵文字😀混ざり',
];
const HOSTS = ['a.test', 'A.test', 'b.test', 'c.test', 'docs.d.test', 'e.test:81', '日本.jp', 'localhost', ...Array.from({ length: 14 }, (_, i) => `n${i}.test`)];

function seedLibrary(db, random, rows) {
  const bookmark = db.prepare("INSERT INTO bookmarks (id, url, title, html_path, status, created_at, updated_at) VALUES (?, ?, ?, 'x.html', 'done', ?, ?)");
  const category = db.prepare('INSERT OR IGNORE INTO bookmark_categories (bookmark_id, category) VALUES (?, ?)');
  const access = db.prepare('INSERT INTO accesses (bookmark_id, accessed_at) VALUES (?, ?)');
  const visit = db.prepare('INSERT OR IGNORE INTO page_visits (url, title, last_seen_at, visit_count) VALUES (?, ?, ?, ?)');
  const dig = db.prepare("INSERT INTO dig_sessions (query, status, created_at) VALUES (?, 'done', ?)");
  const word = db.prepare('INSERT INTO dictionary_entries (term, updated_at) VALUES (?, ?)');
  for (let i = 1; i <= rows; i++) {
    const url = i % 37 === 0 ? 'chrome://settings/x' : i % 41 === 0 ? 'broken' : `https://${random.pick(HOSTS)}/p/${i}`;
    const time = sqlTime(daysAgo(random.next() * 70));
    bookmark.run(i, url, random.pick(TITLES) ?? '', time, time);
    for (let n = random.int(4); n > 0; n--) category.run(i, `分類${random.int(18)}`);
    for (let n = random.int(5); n > 0; n--) access.run(i, sqlTime(daysAgo(random.next() * 50)));
    visit.run(url, random.pick(TITLES), sqlTime(daysAgo(random.next() * 60)), random.pick([0, 1, 1, 2, 2, 30]));
    if (i % 6 === 0) dig.run(random.pick(TITLES) ?? '', sqlTime(daysAgo(random.next() * 60)));
    if (i % 8 === 0) word.run(`${random.pick(TITLES)} ${i}`, sqlTime(daysAgo(random.next() * 60)));
  }
}

const HOME = { lat: 35.6595, lon: 139.7005 };
const metersNorth = (meters) => meters / 111_195;

function seedWalks(db, random, points) {
  const place = db.prepare('INSERT INTO work_locations (name, latitude, longitude, radius_m, is_home) VALUES (?, ?, ?, ?, ?)');
  place.run('自宅', HOME.lat, HOME.lon, null, 1);
  place.run('喫茶店', HOME.lat + metersNorth(900), HOME.lon, 150, 0);
  place.run('図書館', HOME.lat + metersNorth(1100), HOME.lon, 200, 0);
  place.run('', HOME.lat + metersNorth(2500), HOME.lon, 300, 0);
  place.run('座標なし', null, null, 100, 0);
  place.run('二つ目の自宅', HOME.lat + metersNorth(4000), HOME.lon, 100, 1);
  const fix = db.prepare('INSERT INTO gps_locations (user_id, recorded_at, lat, lon, accuracy_m) VALUES (?, ?, ?, ?, ?)');
  let at = daysAgo(40);
  let north = 0;
  for (let i = 0; i < points && at < Date.now() - 60_000; i++) {
    // 散歩・乗り物・滞在・長い空きを混ぜる
    const [gap, step] = random.pick(i % 40 === 0 ? [[3600, 5], [43_200, 0], [50_000, 100]] : [[30, 40], [60, 80], [60, 900], [300, 20], [600, 299], [601, 301], [900, 5], [0, 10]]);
    at += gap * 1000 + random.pick([0, 0, 123]);
    north = Math.max(-300, Math.min(3000, north + step * random.pick([1, -1])));
    const time = random.pick([new Date(at).toISOString(), sqlTime(at), sqlTime(at), new Date(at).toISOString().replace('Z', 'z')]);
    fix.run(i % 50 === 0 ? 'other' : 'me', i % 97 === 0 ? sqlTime(at).replace(' ', 'T') + '+09:00' : time, HOME.lat + metersNorth(north), HOME.lon + random.next() / 5000, random.pick([null, 0, 5, 50, 199.5, 200, 800]));
  }
}

// 日付の境目 (UTC の 0 時と日本の 0 時) をまたぐ行
function seedMidnights(db) {
  const access = db.prepare('INSERT INTO accesses (bookmark_id, accessed_at) VALUES (1, ?)');
  const fix = db.prepare('INSERT INTO gps_locations (recorded_at, lat, lon, accuracy_m) VALUES (?, ?, ?, 5)');
  for (const back of [2, 3, 5]) {
    const day = new Date(Date.now() - back * 86_400_000).toISOString().slice(0, 10);
    for (const time of ['14:59:59', '15:00:00', '23:59:59', '00:00:00']) access.run(`${day} ${time}`);
    ['14:58:00', '14:59:30', '15:00:30', '15:02:00', '23:59:00', '23:59:59'].forEach((time, i) => fix.run(`${day} ${time}`, HOME.lat + metersNorth(60 * i), HOME.lon));
  }
}

function seedDiaries(db) {
  const diary = db.prepare("INSERT INTO diary_entries (date, status, work_minutes) VALUES (?, 'done', ?)");
  for (let back = 0; back < 60; back++) diary.run(new Date(Date.now() - back * 86_400_000).toISOString().slice(0, 10), back % 4 === 0 ? null : (back * 37) % 600);
}

export function seed(db) {
  const random = makeRandom(7);
  seedLibrary(db, random, 900);
  seedWalks(db, random, 3000);
  seedMidnights(db);
  seedDiaries(db);
}

const NAMES = ['categories', 'category-diff', 'timeline', 'domains', 'visit-domains', 'work-hours', 'keywords', 'gps-walking'];
const DAYS = ['', '?days=1', '?days=7', '?days=14', '?days=45', '?days=400', '?days=0', '?days=-5', '?days=x', '?days=3.7', '?days=0.4', '?days=0x10', '?days=%2030%20'];
export const requests = [
  { path: '/api/categories' },
  ...NAMES.flatMap((name) => DAYS.map((days) => ({ path: `/api/trends/${name}${days}` }))),
  { path: '/api/trends/github', note: '設定していない' },
  { path: '/api/trends/none' },
];
const everyTrend = [{ path: '/api/categories' }, ...NAMES.map((name) => ({ path: `/api/trends/${name}` })), { path: '/api/trends/github?days=3' }];
export const variants = [
  inUtc({ seed, requests }),
  { name: 'empty', seed: () => {}, requests: everyTrend },
  { name: 'many', seed: (db) => { const random = makeRandom(99); seedLibrary(db, random, 20_000); seedWalks(db, random, 40_000); }, requests: everyTrend },
];
