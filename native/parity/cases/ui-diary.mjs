// 画面: 日記・週報・さかのぼりの AI ノート
import { mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';

import { addInputColumn, seedProfile } from '../lib/day-samples.mjs';
import { replyMark, saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';
import { allJobsDone } from '../lib/waiting.mjs';

export { fixRow } from '../lib/screens.mjs';

export const namedFiles = ['diary'];

const DAY = '2026-03-07';
const FULL = '2026-03-08';		// 一覧の続きがある日
const HOME = '/ui/diary';
const at = (time, day = DAY) => `${day}T${time}.000Z`;
const sql = (time, day = DAY) => `${day} ${time}`;

function seedDays(db, dir) {
  const entry = db.prepare('INSERT INTO diary_entries (date, work_content, highlights, work_minutes, notes, status, error) VALUES (?, ?, ?, ?, ?, ?, ?)');
  entry.run(DAY, '午前は <b>設計</b> & 実装', '"よい" 1 日', 95, 'メモ 1\n2 行目</textarea><i>', 'done', null);
  entry.run(FULL, null, null, null, null, 'done', null);
  entry.run('2026-03-09', null, null, null, '', 'error', '<落ちた>');
  mkdirSync(join(dir, 'diary'), { recursive: true });
  const commit = (repo) => ({ repo, sha: 'a', message: 'm' });
  writeFileSync(join(dir, 'diary', `${DAY}.json`), JSON.stringify({ metrics: null, github_commits: { commits: [commit('o/one'), commit('o/<two>'), commit('o/<two>')] } }));
  writeFileSync(join(dir, 'diary', '2026-03-09.json'), JSON.stringify({ metrics: null, github_commits: { commits: [], error: '鍵が <無効>' } }));

  const week = db.prepare("INSERT INTO weekly_reports (week_start, week_end, month, week_in_month, summary, github_summary_json, status, error) VALUES (?, ?, ?, 1, ?, ?, ?, ?)");
  week.run('2026-02-23', '2026-03-01', '2026-02', '前の月からの週', null, 'done', null);
  week.run('2026-03-02', '2026-03-08', '2026-03', '週の <まとめ>', '{"repos":[{"repo":"o/week","count":12}],"total":12}', 'done', null);
  week.run('2026-03-09', '2026-03-15', '2026-03', null, null, 'error', null);

  const section = db.prepare('INSERT INTO diary_sections (date, source, title, markdown, updated_at) VALUES (?, ?, ?, ?, ?)');
  section.run(DAY, 'concordia', '今日の <ゴール>', '- できた\n- **まだ** <script>x</script>\n\n[悪い](javascript:alert(1))', '2026-03-07T10:00:00.000Z');
  section.run(DAY, 'other', '別の節', '本文', '2026-03-07T11:00:00.000Z');
  const forecast = db.prepare("INSERT INTO weather_snapshots (fetched_at, date, lat, lon, current_json, hourly_json, daily_json) VALUES (1, ?, 35, 139, NULL, NULL, ?)");
  for (const day of [DAY, FULL, '2026-03-09', '2026-03-10', '2026-03-11']) forecast.run(day, JSON.stringify({ time: [day], weather_code: [61], temperature_max: [12.5], temperature_min: [-0.4], precipitation_sum: [3.25], sunrise: [], sunset: [] }));
}

function seedMaterials(db) {
  const visit = db.prepare("INSERT INTO visit_events (url, domain, title, visited_at, source) VALUES (?, ?, 'x', ?, 'browser')");
  for (let index = 0; index < 15; index += 1) visit.run(`https://n${index}.test/`, `n${index}.test`, sql('01:10:00'));
  for (let index = 0; index < 5; index += 1) visit.run(`https://a.test/${index}`, 'a.test', sql(`0${index}:00:00`));
  db.prepare("INSERT INTO domain_catalog (domain, title, site_name, description, kind, status) VALUES ('a.test', 'x', 'サイト & A', '<説明>', 'news', 'done')").run();

  const bookmark = db.prepare("INSERT INTO bookmarks (id, url, title, html_path, summary, status, created_at, updated_at) VALUES (?, ?, ?, 'x.html', ?, 'done', ?, ?)");
  bookmark.run(1, 'https://b.test/?x=1&y=2', '題名 <1>', '要約', sql('02:00:00'), sql('02:00:00'));
  bookmark.run(2, 'javascript:alert(1)', '', null, sql('02:01:00'), sql('02:01:00'));
  for (let index = 0; index < 25; index += 1) bookmark.run(100 + index, `https://many.test/${index}`, `続き ${index}`, null, sql('02:00:00', FULL), sql('02:00:00', FULL));
  db.exec(`INSERT INTO accesses (bookmark_id, accessed_at) VALUES (1, '${sql('03:00:00')}'), (1, '${sql('04:00:00')}'), (100, '${sql('04:00:00')}')`);
  const dig = db.prepare("INSERT INTO dig_sessions (id, query, status, created_at, result_json) VALUES (?, ?, 'done', ?, ?)");
  dig.run(1, '調べもの <1>', sql('05:00:00'), JSON.stringify({ summary: '分かった & こと', sources: [{ url: 'https://s.test/', title: 's' }] }));
  for (let index = 0; index < 22; index += 1) dig.run(10 + index, `続きのディグ ${index}`, sql('05:00:00', FULL), '{}');

  const meal = db.prepare("INSERT INTO meals (id, photo_path, eaten_at, description, calories, additions_json, nutrients_json, ai_status) VALUES (?, 'x.jpg', ?, ?, ?, ?, ?, 'done')");
  meal.run(1, at('03:15:00'), 'カレー <大盛り>', 812, JSON.stringify([{ name: 'らっきょう', calories: 20 }, { name: '水', calories: null }]), JSON.stringify({ protein_g: 20.25, fat_g: 10.1, carbs_g: 55, sodium_mg: 800 }));
  meal.run(2, at('10:00:00'), null, null, null, null);

  const event = db.prepare('INSERT INTO activity_events (kind, occurred_at, source, ref_id, content) VALUES (?, ?, ?, ?, ?)');
  event.run('git_commit', at('01:30:00'), 'Memoria', '0123456789abcdef', '直し <x>');
  event.run('claude_code_prompt', at('01:40:00'), null, 'p1', '指示');
  event.run('task_done', at('01:50:00'), '', 't1', '');
  for (let index = 0; index < 130; index += 1) event.run('git_commit', at(`01:${String(index % 60).padStart(2, '0')}:00`, FULL), 'r', `s${index}`, `コミット ${index}`);
  seedWalk(db);
}

/** 自宅に 2 時間 → 歩き 10 分 → 乗り物 10 分 → 作業場所に 2 時間 */
function seedWalk(db) {
  const north = (meters) => 35.6595 + meters / 111_195;
  const place = db.prepare('INSERT INTO work_locations (name, latitude, longitude, radius_m, is_home) VALUES (?, ?, 139.7, 150, ?)');
  place.run('自宅', north(0), 1);
  place.run('喫茶 <店>', north(10_700), 0);
  const fix = db.prepare("INSERT INTO gps_locations (user_id, device_id, recorded_at, lat, lon, accuracy_m, samples_count, place_resolved_at) VALUES ('me', 'phone', ?, ?, 139.7, 5, 1, 1)");
  const walk = [['00:00:00', 0], ['01:00:00', 1], ['02:00:00', 0], ['02:10:00', 700], ['02:20:00', 10_700], ['03:20:00', 10_701], ['04:20:00', 10_700]];
  for (const [time, meters] of walk) fix.run(at(time), north(meters));
}

const open = (path, more = {}) => ({ screen: { path, ...more } });
const both = (method, path, body, screen, note) => ({ method, path, body, screen, note });
/** 天気を取っていない日を開くと、Node 版の画面と同じに 404 を 1 つ残す */
const openWithoutWeather = (day, more) => both('GET', `/api/weather/snapshot/${day}`, undefined, { path: `${HOME}?date=${day}`, ...more });

const LOOKING = [
  open(HOME, { shows: ['暦から日を選ぶと', 'class="tab active" href="/ui/diary"', '💡 ヘルプ', '今日</a>'], hides: ['id="diary-writing"'] }),
  open(`${HOME}?month=2026-03`, { shows: ['2026年3月', 'title="2026-03-07: あり"', 'class="day error  "', '第1週 (02/23〜03/01)<span class="mark done"', '第2週 (03/02〜03/08)<span class="mark done"', '第3週 (03/09〜03/15)<span class="mark error"', '第4週 (03/16〜03/22)<span class="mark " title="まだありません">+', '?month=2026-02"', '?month=2026-04"', 'from=2026-03-01&amp;to=2026-03-31'], hides: ['2026-03-32', '第7週', 'data-refresh="5"'] }),
  open(`${HOME}?month=2024-02`, { shows: ['title="2024-02-29:', '第1週 (01/29〜02/04)'], hides: ['2024-02-30'] }), open(`${HOME}?month=2026-01`, { shows: ['month=2025-12'] }), open(`${HOME}?month=2025-12`, { shows: ['month=2026-01'] }),
  open(`${HOME}?month=2026-13`, { hides: ['2026年13月'] }), open(`${HOME}?month=x`), open(`${HOME}?month=0000-00`),
  open(`${HOME}?date=${DAY}`, { shows: [
    '2026/3/7 (土)', '13/0℃', '☔3.3mm', '完了', '推定作業 1時間35分', '再生成</button>', '午前は &lt;b&gt;設計&lt;/b&gt; &amp; 実装', '&quot;よい&quot; 1 日', 'class="day done  selected"',
    'メモ 1\n2 行目&lt;/textarea&gt;&lt;i&gt;</textarea>', '今日の &lt;ゴール&gt;', '<b>まだ</b> &lt;script&gt;', '別の節', '2026/3/7 19:00:00',
    'サイト &amp; A', '5 件 (25.0%)', 'その他', '&lt;説明&gt;', '/ui/database/domain?open=a.test', '10 閲覧: 16 件', '10 開発活動: 3 件',
    '/ui/database/bookmarks?open=1', '題名 &lt;1&gt;', 'href="https://b.test/?x=1&amp;y=2"', '×2', '<span>javascript:alert(1)</span>', '続き 0', '/ui/dig?open=1', '調べもの &lt;1&gt;', '分かった &amp; こと',
    '合計 832 kcal', '(2 食)', 'src="/api/meals/1/photo"', '12:15', 'カレー &lt;大盛り&gt;', '＋らっきょう 20kcal, ＋水', '(未記入)', '— kcal', 'P 20g', 'PFC P:', '男性 / 30歳 / 62.5kg / 171.2cm / 活動 light',
    'o/&lt;two&gt;', '2 件</dd>', '合計 3 件 (git commit 1 件 / Claude Code 指示 1 件)', '直し &lt;x&gt;', '0123456789ab<', '10:30', 'task_done',
    '🏢 喫茶 &lt;店&gt;', '仕事中', '合計 3時間10分', '喫茶 &lt;店&gt; 1時間', '🚶 歩き', '>10分<', '自宅</dt>',
  ], hides: ['<b>設計', '<script>x', 'href="javascript:', 'もっと表示', 'data-refresh="3"'] }),
  open(`${HOME}?date=2026-03-09`, { shows: ['エラー: &lt;落ちた&gt;', 'GitHub: 鍵が &lt;無効&gt;', 'アクセスログなし', '新規ブックマークなし', '再訪なし', 'この日のディグはなし', 'この日の食事記録はなし', '記録されていません', 'GPS の記録がありません', '1 時間以上いた記録はありません'] }),
  openWithoutWeather('2026-03-20', { shows: ['未作成', '作成</button>', 'この日の日記はまだ作成されていません', 'コミットの記録はありません'], hides: ['推定作業', '℃'] }),
  both('GET', '/api/diary/2026-3-7', undefined, { path: `${HOME}?date=2026-3-7`, status: 400, shows: ['id="failure"', 'invalid date'] }),
  open(`${HOME}?date=${FULL}`, { shows: ['(なし)', '10 / 25 件表示中', `/ui/diary/${FULL}/bookmarks?kind=created&amp;offset=10`, '10 / 22 件表示中', `/ui/diary/${FULL}/digs?offset=10`, '100 / 130 件表示中', `/ui/diary/${FULL}/activity?offset=100`] }),
  open(`${HOME}/${FULL}/bookmarks?kind=created&offset=20`, { shows: ['続き 24', '25 / 25 件表示中', 'id="created-bookmarks"'], hides: ['続き 19<', 'もっと表示'] }), open(`${HOME}/${DAY}/bookmarks?kind=accessed`, { shows: ['題名 &lt;1&gt;', '×2', 'id="accessed-bookmarks"'] }),
  open(`${HOME}/${FULL}/digs?offset=20`, { shows: ['22 / 22 件表示中', 'id="day-digs"'] }), open(`${HOME}/${FULL}/digs?offset=-1`, { shows: ['20 / 22 件表示中'] }), open(`${HOME}/${FULL}/activity?offset=100`, { shows: ['130 / 130 件表示中', 'id="day-activity"'] }),
  open(`${HOME}/progress?date=${DAY}`, { shows: ['id="diary-calendar"', 'id="diary-writing"', 'id="diary-commits"'], hides: ['id="diary-sections"'] }), open(`${HOME}/progress?week=2026-03-02`, { shows: ['id="diary-week"', '週の &lt;まとめ&gt;'] }), open(`${HOME}/progress`),
  open(`${HOME}?week=2026-03-02`, { shows: ['2026/3/2 (月) 〜 2026/3/8 (日)', '週の &lt;まとめ&gt;', 'o/week', '12 件', 'class="active "', '再生成</button>'] }), open(`${HOME}?week=2026-03-09`, { shows: ['エラー: 不明', 'コミットの記録はありません'] }), open(`${HOME}?week=2026-03-16`, { shows: ['この週の週報はまだ作成されていません', '作成</button>'] }),
  both('GET', '/api/weekly/x', undefined, { path: `${HOME}?week=x`, status: 400, shows: ['invalid week_start'] }),
  open(`${HOME}/ai-notes?from=2026-03-01&to=2026-03-31`, { shows: ['対象 2 日', '日記のある日 3 日', 'id="note-2026-03-08"', `action="/ui/diary/2026-03-09/ai-note"`], hides: ['id="note-2026-03-07"'] }),
  open(`${HOME}/ai-notes?from=2026-03-01&to=2026-03-31&all=1`, { shows: ['対象 3 日', 'value="1" checked', '記事 1 本'] }), open(`${HOME}/ai-notes?from=2025-01-01&to=2025-01-02`, { shows: ['この期間に日記はありません'] }), open(`${HOME}/ai-notes?from=${DAY}&to=${DAY}`, { shows: ['全部もう生成済み'] }),
  both('GET', `/api/ai/digest/candidates?from=x&to=${DAY}`, undefined, { path: `${HOME}/ai-notes?from=x&to=${DAY}`, status: 400, shows: ['required'] }),
];

const day = (date, name) => `${HOME}/${date}/${name}`;
const wish = replyMark('書き直した本文\n\nWORK_MINUTES: 30');
const CHANGING = [
  both('PATCH', `/api/diary/${DAY}`, { notes: ' 直した\n2 行目 \n' }, { path: day(DAY, 'notes'), form: { notes: ' 直した\n2 行目 \n' }, from: `${HOME}?date=${DAY}`, shows: ['メモを保存しました', ' 直した\n2 行目 \n</textarea>'] }, '前後の空白と改行も、そのまま'),
  both('PATCH', '/api/diary/2026-03-10', { notes: '' }, { path: day('2026-03-10', 'notes'), form: { notes: '' }, shows: ['メモを保存しました', '2026-03-10: メモだけ', '作成</button>'], hides: ['badge busy'] }, '無い日に、空のメモ。書いていないので、作成を押せる'),
  both('PATCH', '/api/diary/x', { notes: 'a' }, { path: day('x', 'notes'), form: { notes: 'a' }, status: 400, shows: ['invalid date'] }),
  both('POST', '/api/diary/2026-03-11/generate', { improve: '' }, { path: day('2026-03-11', 'generate'), form: {}, shows: ['2026-03-11 の日記を生成キューに入れました'] }), allJobsDone, open(`${HOME}?date=2026-03-11`, { shows: ['完了', '再生成</button>'] }),
  both('POST', `/api/diary/${DAY}/generate`, { improve: wish }, { path: day(DAY, 'improve'), form: { improve: `  ${wish}\n` }, from: `${HOME}?date=${DAY}`, shows: ['書いた指示を足して生成キューに入れました'] }), allJobsDone, open(`${HOME}?date=${DAY}`, { shows: ['書き直した本文', '推定作業 30分'] }),
  open(day(DAY, 'improve'), { form: { improve: ' \n ' }, status: 400, shows: ['直したいことを書いてから'] }), both('POST', '/api/diary/x/generate', { improve: '' }, { path: day('x', 'generate'), form: {}, status: 400, shows: ['invalid date'] }),
  open(day(DAY, 'sections/other/delete'), { form: { confirm: '「別の節」 (other) を削除しますか？' }, shows: ['「別の節」 (other) を削除しますか？', 'はい'] }), open(`${HOME}?date=${DAY}`, { shows: ['別の節'] }),
  both('DELETE', `/api/diary/${DAY}/sections/other`, undefined, { path: day(DAY, 'sections/other/delete'), form: {}, from: `${HOME}?date=${DAY}`, shows: ['削除しました'], hides: ['別の節'] }),
  both('DELETE', `/api/diary/${DAY}/sections/other`, undefined, { path: day(DAY, 'sections/other/delete'), form: {}, shows: ['削除しました'] }, 'もう無い節'), both('DELETE', `/api/diary/${DAY}/sections/NG`, undefined, { path: day(DAY, 'sections/NG/delete'), form: {}, status: 400, shows: ['invalid source'] }),
  both('POST', '/api/weekly/2026-03-16/generate', undefined, { path: `${HOME}/weeks/2026-03-16/generate`, form: {}, shows: ['2026-03-16 の週報を生成キューに入れました'] }), allJobsDone, open(`${HOME}?week=2026-03-16`, { shows: ['完了'] }),
  both('POST', '/api/weekly/x/generate', undefined, { path: `${HOME}/weeks/x/generate`, form: {}, status: 400, shows: ['invalid week_start'] }),
  open(`${HOME}/weeks/2026-03-02/delete`, { form: { confirm: '2026-03-02 の週報を削除しますか？' }, shows: ['はい'] }), both('DELETE', '/api/weekly/2026-03-02', undefined, { path: `${HOME}/weeks/2026-03-02/delete`, form: {}, shows: ['週報を削除しました', '2026年3月', '暦から日を選ぶと'] }),
  both('POST', '/api/ai/digest/run-now', { date: DAY }, { path: day(DAY, 'ai-note'), form: {}, from: `${HOME}?date=${DAY}`, shows: ['2026-03-07: AI記事 1 本 / 記事ネタ 0 件を生成しました'] }), both('POST', '/api/ai/digest/run-now', { date: '2026-03-09' }, { path: day('2026-03-09', 'ai-note'), form: {}, from: `${HOME}/ai-notes?from=2026-03-01&to=2026-03-31`, shows: ['2026-03-09: AI記事 0 本', 'id="note-days"'] }),
  open(day(DAY, 'delete'), { form: { confirm: '削除しますか？' }, shows: ['削除しますか？', 'はい'] }), both('DELETE', `/api/diary/${DAY}`, undefined, { path: day(DAY, 'delete'), form: {}, shows: ['日記を削除しました', 'title="2026-03-07: まだありません"'] }),
];

const TOPIC = { title: '記事の題', summary: replyMark('# 記事\n\n本文'), angle: '角度', topicKey: 'k', sourceRefs: [{ kind: 'git_commit', ref: 'r', repo: 'Memoria' }] };
export async function setup() {
  const llm = await startFakeApi();
  const logs = mkdtempSync(join(tmpdir(), 'memoria-session-logs-'));
  writeFileSync(join(logs, `${DAY}.md`), `作業の記録 ${replyMark([TOPIC])}`);
  writeFileSync(join(logs, '2026-03-09.md'), `題材の無い日 ${replyMark([])}`);
  const tasks = ['diary_work', 'diary_highlights', 'diary_weekly', 'article_topics', 'article_write', 'article_tags'];
  return {
    env: { MEMORIA_SESSION_LOG_DIR: logs },
    seed: (db, dir) => {
      addInputColumn(db);
      saveSettings(db, { 'llm.gamma.base_url': `${llm.base}/scripted/v1`, ...Object.fromEntries(tasks.map((task) => [`llm.${task}.provider`, 'gamma'])) });
      seedProfile(db);
      seedDays(db, dir);
      seedMaterials(db);
      db.prepare("INSERT INTO ai_articles (title, body_md, origin, for_date, created_at) VALUES ('x', 'x', 'digest', ?, 'x')").run(DAY);
    },
    requests: [...LOOKING, ...CHANGING],
    check: llm.unpaired,
    stop: async () => { llm.close(); rmSync(logs, { recursive: true, force: true }); },
  };
}

/** 週報の、1 日が前の月にある週も、一覧の印に出す */
export const variants = [
  { name: 'utc', env: { TZ: 'UTC' }, seed: (db) => addInputColumn(db), requests: [open(`${HOME}?month=2026-03`, { shows: ['第1週 (02/23〜03/01)'] })] },
];
