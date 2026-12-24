// 画面: ログ (支出のほか)。日付は決めた 1 日を見る
import { NO_CLAUDE, saveSettings } from '../lib/fake-llm-api.mjs';
import { both, fixRow as withoutScreens, open } from '../lib/screens.mjs';
import { allJobsDone } from '../lib/waiting.mjs';
import { finished as collected, setupWith as setupThroughput } from './dev-throughput.mjs';
import { LIBRARY, named, scene as steamScene } from './steam.mjs';

const at = (sub, query = '') => `/ui/worklog/${sub}${query}`;
const DAY = '?date=2026-03-05';
const EMPTY = '?date=2025-01-01';
const post = { x: '1' };
const MANY = 130;		// 1 回に出す指示の数 (100) より多く

function seed(db) {
  saveSettings(db, { ...NO_CLAUDE, 'features.activity.app_sampling.enabled': '1' });
  const event = db.prepare('INSERT INTO activity_events (kind, occurred_at, source, ref_id, content, metadata_json) VALUES (?, ?, ?, ?, ?, ?)');
  event.run('git_commit', '2026-03-05T01:02:03Z', 'o/first <b>', 'abcdef0123456', '件名 & <script>alert(1)</script>\n\n本文', '{"branch":"feat/<i>","author":"著者 \\"名\\""}');
  event.run('git_commit', '2026-03-05T02:00:00Z', 'o/second', '1', '2 つめのリポ 1', null); event.run('git_commit', '2026-03-05T03:00:00Z', 'o/second', '2', '2 つめのリポ 2', '{壊れた'); event.run('git_commit', '2026-03-05T04:00:00Z', null, null, null, '[]');
  event.run('git_commit', '2026-03-04T14:59:59Z', 'o/yesterday', 'y', '前の日', null);
  for (let index = 0; index < MANY; index += 1) event.run('claude_code_prompt', `2026-03-05T05:${String(index % 60).padStart(2, '0')}:${String(Math.floor(index / 60)).padStart(2, '0')}Z`, 'PC', `p${index}`, index === 0 ? `長い <指示> ${'あ'.repeat(300)}終わり` : `指示 ${index}`, '{"cwd":"C:/a & b","branch":"main"}');
  event.run('codex_prompt', '2026-03-05T06:00:00Z', null, 'c', ' \n ', null); event.run('gemini_prompt', '2026-03-05T06:00:00Z', 'cli', 'g', 'Gemini へ <b>', null);
  const chat = db.prepare("INSERT INTO external_chat_messages (source, role, content, metadata_json, received_at) VALUES (?, 'assistant', ?, ?, ?)");
  chat.run('gemini-web', '答え <b>', '{"title":"題 & 1","url":"https://g.test/?a=1&b=2"}', '2026-03-05 01:00:00'); chat.run('gemini-web', '答え 2', '{"url":"javascript:alert(1)"}', '2026-03-04 16:00:00'); chat.run('gemini-web', '壊れた控え', '{', '2026-03-05 02:00:00'); chat.run('gemini-web', '次の日の答え', null, '2026-03-05 15:30:00'); chat.run('other', 'ほかの相手', null, '2026-03-05 01:00:00');
  const visit = db.prepare('INSERT INTO page_visits (url, title, first_seen_at, last_seen_at, visit_count) VALUES (?, ?, ?, ?, ?)');
  visit.run('https://known.test/1?a=1&b=2', '題名 <b>', '2026-03-05 00:00:00', '2026-03-05 03:00:00', 3); visit.run('https://new.invalid/x', '', '2026-03-05 00:00:00', '2026-03-05 02:00:00', 1); visit.run('javascript:alert(1)', '悪い番地', '2026-03-05 00:00:00', '2026-03-05 01:00:00', 1);
  for (let index = 0; index < 105; index += 1) visit.run(`https://known.test/many/${index}`, `頁 ${index}`, '2026-03-05 00:00:00', `2026-03-05 00:${String(index % 60).padStart(2, '0')}:00`, 1);
  db.exec("INSERT INTO domain_catalog (domain, site_name, status) VALUES ('known.test', 'x', 'done')");
  db.exec("INSERT INTO bookmarks (id, url, title, html_path, status, created_at, updated_at) VALUES (7, 'https://known.test/1?a=1&b=2', 'しおり <i>', '', 'done', '2025-01-01 00:00:00', '2025-01-01 00:00:00')");
  const dig = db.prepare('INSERT INTO dig_sessions (id, query, status, result_json, created_at) VALUES (?, ?, ?, ?, ?)');
  dig.run(1, '問い <b>', 'done', '{"summary":"まとめ & x","sources":[{"url":"https://a.test/"}]}', '2026-03-05 01:00:00'); dig.run(2, '落ちた問い', 'error', null, '2026-03-05 02:00:00');
  db.exec("INSERT INTO applications (process_name, name, kind, status) VALUES ('Code', 'エディタ', 'work', 'done'), ('game', 'ゲーム <b>', 'game', 'done'), ('x<y', NULL, 'odd', 'done')");
  const sample = db.prepare('INSERT INTO app_samples (sampled_at, process_name, sample_interval_sec) VALUES (?, ?, ?)');
  sample.run('2026-03-05 01:00:00', 'Code', 5400); sample.run('2026-03-05 02:00:00', 'game', 600); sample.run('2026-03-05 02:00:00', 'x<y', 90);
  db.exec("INSERT INTO steam_activity (sampled_at, appid, name, playtime_2weeks_min, playtime_forever_min) VALUES ('2026-03-05 01:00:00', 10, 'Steam <b>', 90, 600)");
  const server = db.prepare('INSERT INTO server_events (type, occurred_at, ended_at, duration_ms, details_json) VALUES (?, ?, ?, ?, ?)');
  server.run('downtime', '2026-03-05T01:00:00.000Z', '2026-03-05T02:00:00.000Z', 3_600_000, '{"reason":"<b>"}'); server.run('stop', '2026-03-05T00:00:00.000Z', null, null, null); server.run('変な種類', '2026-03-05T03:00:00.000Z', null, null, '{');
  db.exec("INSERT INTO app_http_errors (occurred_at, method, path, status) VALUES ('2026-03-05T00:00:00.000Z', 'GET', '/api/x<y>', 502), ('2026-03-05T01:00:00.000Z', 'POST', '/api/y', 400)");
}

/** 名前を引けなかったときの文は、部品によって違う */
function fixRow(table, row) {
  if (table === 'domain_catalog' && row.error?.startsWith('fetch: ')) return { ...row, error: 'fetch: <理由>' };
  return withoutScreens(table, row);
}

const research = (form, body, screen) => both('POST', '/api/external-chat/messages', { source: 'gemini-web', role: 'assistant', ...body }, { path: at('gemini', '/research'), form, from: at('gemini', DAY), shows: ['保存しました'], ...screen });
/** 前の画面は、控えのあとに、その日の活動にも 1 件送る */
const alsoRecorded = (content, url) => both('POST', '/api/activity/event', { kind: 'gemini_prompt', source: 'gemini-web', content, metadata: { via: 'manual-research-log', url } }, { path: at('gemini') }, '前の画面が続けて送るもの');

const DAILY = [
  open(at('errors'), { shows: ['HTTP 502', '/api/x&lt;y&gt;', 'badge busy">HTTP 400', '2026/3/5 9:00:00', 'id="page-errors"', 'worklog-errors.js'] }),
  open(at('schedule', DAY), { shows: ['稼働中', '⚠ 5 分を超えて停止', '3,600 秒', '&lt;b&gt;', '🛑 停止', '変な種類', '3 件', 'href="/ui/worklog/github?date=2026-03-05"', 'value="2026-03-05"'] }), open(at('schedule', EMPTY), { shows: ['この日の記録はありません', 'サーバの起動や停止はありません'] }),
  open(at('github', DAY), { shows: ['4 コミット / o/second 2 / (不明) 1 / o/first &lt;b&gt; 1', '<code>abcdef0</code>', 'feat/&lt;i&gt;', '著者 &quot;名&quot;', '&lt;script&gt;', '10:02'], hides: ['<script>alert', '前の日'] }), open(at('github', EMPTY), { shows: ['この日の git commit はありません'] }),
  open(at('github', '?date=x'), { shows: ['この日の git commit はありません'] }), open(at('github', '?date=2026-02-30'), { hides: ['2026-02-30"'] }),
  open(at('claude', DAY), { shows: ['130 件', '100 / 130 件表示中', 'offset=100', 'C:/a &amp; b'], hides: ['長い &lt;指示'] }), open(at('claude', `${DAY}&offset=100`), { shows: ['長い &lt;指示&gt;', '終わり</p>', '130 / 130'], hides: ['もっと表示'] }), open(at('claude', EMPTY), { shows: ['この日の Claude Code への指示はありません'] }),
  open(at('codex', DAY), { shows: ['Codex の指示 1 件'] }), open(at('codex', EMPTY), { shows: ['hook を設定していなければ'] }),
  open(at('gemini', DAY), { shows: ['Gemini へ &lt;b&gt;', '題 &amp; 1', 'https://g.test/?a=1&amp;b=2', '答え &lt;b&gt;', '答え 2', '壊れた控え', '(題なし)', '<span>javascript:alert(1)</span>'], hides: ['次の日の答え', 'ほかの相手', 'href="javascript'] }), open(at('gemini', EMPTY), { shows: ['この日の Gemini への指示はありません', '控えはありません'] }),
  open(at('gemini', '/research'), { form: { title: 'x', url: '', content: '  ' }, status: 400, shows: ['答えを貼り付けてください'] }),
  research({ title: ' 題 <b> ', url: ' https://g.test/ ', content: ' 答え\n2 行目 ' }, { content: '答え\n2 行目', metadata: { title: '題 <b>', url: 'https://g.test/', kind: 'research' } }), alsoRecorded('題 <b>', 'https://g.test/'),
  research({ title: '', url: '', content: 'い'.repeat(130) }, { content: 'い'.repeat(130), metadata: { title: '', url: '', kind: 'research' } }), alsoRecorded('い'.repeat(120), ''), open(at('gemini'), { shows: ['題 &lt;b&gt;', 'い'.repeat(130)] }),
  open(at('browsing', DAY), { shows: ['108 ページ / 110 回', '題名 &lt;b&gt;', '★ 保存済み', '×3', 'https://known.test/1?a=1&amp;b=2', '100 / 108 件表示中', 'open=7', 'しおり &lt;i&gt;', '106 ページ / 108 回', 'name="domain" value="new.invalid"', '<span>悪い番地</span>'], hides: ['href="javascript', 'name="domain" value="known.test"'] }),
  open(at('browsing', `${DAY}&offset=100`), { shows: ['108 / 108'] }), open(at('browsing', EMPTY), { shows: ['この日のページ閲覧の記録はありません', 'また開いたブックマークはありません'] }),
  both('POST', '/api/domains/new.invalid/regenerate', undefined, { path: at('browsing', '/register'), form: { domain: 'new.invalid' }, from: at('browsing', DAY), shows: ['「new.invalid」を辞書に入れました'], hides: ['name="domain" value="new.invalid"'] }), allJobsDone,
  both('POST', '/api/domains/localhost/regenerate', undefined, { path: at('browsing', '/register'), form: { domain: 'localhost' }, status: 400, shows: ['id="failure"'] }),
  open(at('dig', DAY), { shows: ['ディグ 2 件', '問い &lt;b&gt;', 'まとめ &amp; x', '情報源 1 件', '失敗', '/ui/dig?open=1'] }), open(at('dig', EMPTY), { shows: ['この日のディグはありません'] }),
  open(at('activity', DAY), { shows: ['仕事の時間: 1時間30分', '90 分 / 1 回', 'x&lt;y', '🎮 ゲーム', 'odd', 'この PC に入っていない', '記録は切ってあります'], hides: ['Steam &lt;b&gt;', '入れられます'] }), open(at('activity', EMPTY), { shows: ['この日の記録はまだありません', '仕事の時間: 0分'] }),
  open(at('games', DAY), { shows: ['Steam &lt;b&gt;', 'ゲーム &lt;b&gt;', '10 分'] }), open(at('games', EMPTY), { shows: ['この日のゲームの記録はありません'] }),
  { method: 'PATCH', path: '/api/activity/settings', body: { app_sampling: false } }, open(at('activity', DAY), { shows: ['はじめは切ってあります', '記録は切ってあります'], hides: ['仕事の時間'] }), open(at('games', EMPTY), { shows: ['はじめは切ってあります'] }),
];

const steam = steamScene({ files: LIBRARY, seed: (db) => saveSettings(db, { 'features.activity.steam.enabled': '0' }), requests: [
  both('POST', '/api/activity/steam/sample-now', undefined, { path: at('activity', '/steam/sample'), form: post, shows: ['Steam (vdf) から'] }), named(2),
  both('POST', '/api/activity/steam/resolve-now', undefined, { path: at('activity', '/steam/names'), form: post, shows: ['名前が分かったもの'] }),
] });
const noSteam = steamScene({ requests: [both('POST', '/api/activity/steam/sample-now', undefined, { path: at('activity', '/steam/sample'), form: post, status: 502, shows: ['Steam から取得できませんでした: '] })] });

/** 覚えている集計の時刻が変わるまで、画面は取り直す */
const throughput = () => setupThroughput({ env: { FAKE_GH_TOKEN: 'gh-token' } }, [
  open(at('throughput'), { shows: ['直近 30 日の開発量', '最後の集計', 'data-refresh=""', '<progress max="', '今すぐ集計', '⚠', '—</td>'], hides: ['集計しています'] }), open(at('throughput', '?after=none'), { shows: ['data-refresh=""'] }),
  both('POST', '/api/dev-throughput/sync', undefined, { path: at('throughput', '/collect'), form: post, shows: ['集計しています', 'data-refresh="3"'] }), collected,
]);

export const requests = DAILY;
export { fixRow, seed };
export const variants = [{ name: 'steam', setup: steam }, { name: 'no-steam', setup: noSteam }, { name: 'throughput', setup: throughput }].map((one) => ({ fixRow, ...one }));
