// 画面: 傾向。値は trends.mjs と github-trend.mjs が比べているので、ここは画面に出ることを見る
import { once } from 'node:events';
import { createServer } from 'node:http';

import { daysAgo, sqlTime } from '../lib/samples.mjs';

export { fixRow } from '../lib/screens.mjs';

const HOME = '/ui/trends';
const localDay = (back) => new Date(Date.now() - back * 86_400_000).toLocaleDateString('sv-SE', { timeZone: 'Asia/Tokyo' });
const label = (back) => localDay(back).slice(5);

export function seed(db) {
  const bookmark = db.prepare("INSERT INTO bookmarks (id, url, title, html_path, status, created_at, updated_at) VALUES (?, ?, ?, 'x.html', 'done', ?, ?)");
  const category = db.prepare('INSERT INTO bookmark_categories (bookmark_id, category) VALUES (?, ?)');
  const access = db.prepare('INSERT INTO accesses (bookmark_id, accessed_at) VALUES (?, ?)');
  [[1, 0.1], [2, 0.1], [3, 9], [4, 9], [5, 9], [6, 40]].forEach(([id, back]) => {
    const time = sqlTime(daysAgo(back));
    bookmark.run(id, `https://${id < 3 ? 'a' : 'b'}.test/${id}`, 'Vulkan のメモリ', time, time);
    category.run(id, id < 3 ? '新しい & <分類>' : '減った分類');
    access.run(id, time);
  });
  db.prepare("INSERT INTO page_visits (url, title, last_seen_at, visit_count) VALUES ('https://unsaved.test/', 'Vulkan 隠した語', ?, 7)").run(sqlTime(daysAgo(0.1)));
  db.exec("INSERT INTO user_stopwords (word, lower) VALUES ('隠した語', '隠した語')");
  const diary = db.prepare("INSERT INTO diary_entries (date, status, work_minutes) VALUES (?, 'done', ?)");
  [[1, 90], [2, 125], [3, null], [20, 600]].forEach(([back, minutes]) => diary.run(localDay(back), minutes));
}

/** 昨日の 1 日: 自宅 → 歩き → 登録した 7 か所を 30 分ずつ → 登録していない所 */
function seedWalks(db) {
  const north = (meters) => 35.6595 + meters / 111_195;
  const place = db.prepare('INSERT INTO work_locations (name, latitude, longitude, radius_m, is_home) VALUES (?, ?, 139.7, 100, ?)');
  place.run('自宅', north(0), 1);
  for (let index = 1; index <= 7; index += 1) place.run(index === 1 ? '喫茶 <店>' : `場所 ${index}`, north(index * 1000), 0);
  const fix = db.prepare("INSERT INTO gps_locations (recorded_at, lat, lon, accuracy_m, place_resolved_at) VALUES (?, ?, 139.7, 5, 1)");
  let time = Date.parse(`${localDay(1)}T00:00:00Z`);
  const stay = (meters, minutes) => {
    for (let passed = 0; passed <= minutes; passed += 5) { fix.run(new Date(time).toISOString(), north(meters)); time += 5 * 60_000; }
  };
  stay(0, 30);
  for (let meters = 60; meters <= 600; meters += 60) { fix.run(new Date(time).toISOString(), north(meters)); time += 60_000; }
  for (let index = 1; index <= 7; index += 1) stay(index * 1000, index === 1 ? 60 : 30);
  stay(20_000, 20);
  db.exec("INSERT INTO app_settings (key, value) VALUES ('user.weight_kg', '70')");
}

const open = (path, more = {}) => ({ screen: { path, ...more } });

export const requests = [
  open(HOME, { shows: [
    'value="7" selected', `data-load="${HOME}/commits?days=7"`, '新規保存', label(0), '1 日の作業時間 (推定)', '直近 2 日の合計 <strong>3.6時間</strong>', '1.5時間', '2.1時間',
    '新しい &amp; &lt;分類&gt;', '/ui/database/bookmarks?category=%E6%96%B0', '新規 2', '<strong class="up">+2</strong>', '3 → 0', '<strong class="down">-3</strong>', '/ui/words?word=vulkan',
    '/ui/database/domain?open=a.test', '/ui/database/domain?open=unsaved.test', 'GPS 軌跡が記録されていません',
  ], hides: ['隠した語', '<分類>', '10.0時間'] }),
  open(`${HOME}?days=30`, { shows: ['value="30" selected', '10.0時間', '直近 3 日の合計'] }), open(`${HOME}?days=365`, { shows: ['commits?days=365'] }), open(`${HOME}?days=5`, { shows: ['value="7" selected'] }), open(`${HOME}?days=%3Ci%3E`, { shows: ['value="7" selected'], hides: ['<i>'] }),
  open(`${HOME}/commits?days=7`, { shows: ['<div id="trend-commits" hidden></div>'] }),
];

async function setupGithub(answer) {
  const server = createServer((req, res) => {
    const [status, body] = answer(new URL(req.url, 'http://github.test'));
    res.writeHead(status, { 'content-type': 'application/json' }).end(JSON.stringify(body));
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return { env: { MEMORIA_GITHUB_API_BASE: `http://127.0.0.1:${server.address().port}` }, stop: async () => { server.closeAllConnections(); server.close(); } };
}
const commit = { sha: 'a', commit: { message: 'm', author: { date: new Date(Date.now() - 86_400_000).toISOString() }, committer: { date: new Date(Date.now() - 86_400_000).toISOString() } } };
const watching = (db) => db.exec("INSERT INTO app_settings (key, value) VALUES ('diary.github_user', 'me'), ('diary.github_token', 'dummy-token'); INSERT INTO repo_watch (provider, owner, name, html_url, sort_order) VALUES ('github', 'o', '<one>', 'x', 0)");

export const variants = [
  { name: 'walked', seed: seedWalks, requests: [open(HOME, { shows: ['歩いて使ったカロリー', '体重 70kg', ' kcal</strong>', '自宅の外にいた時間', '移動</span>', '喫茶 &lt;店&gt;', '不明・その他', 'class="c1"', '場所 2'], hides: ['GPS 軌跡が記録されていません'] })] },
  { name: 'empty', seed: () => {}, requests: [open(HOME, { shows: ['作業時間が記録された日記がまだありません', 'データなし', 'GPS 軌跡が記録されていません'] })] },
  { name: 'commits', seed: watching, setup: () => setupGithub(() => [200, [commit, commit]]), requests: [open(`${HOME}/commits?days=7`, { shows: ['期間内 <strong>2</strong> コミット / 1 リポジトリ', 'o/&lt;one&gt;', label(1)] })] },
  { name: 'commits-fail', seed: watching, setup: () => setupGithub(() => [401, { message: 'Bad credentials' }]), requests: [open(`${HOME}/commits?days=7`, { shows: ['id="trend-commits"'] })] },
];
