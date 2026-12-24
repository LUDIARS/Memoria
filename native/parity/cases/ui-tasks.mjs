// 画面: タスク。Actio は偽物で、両方の本体に 1 つずつ立て、書き込みの要求の並びを比べる (画面は、読む要求の数が API と違う)
import { actioTask, callDifferences, startActioPair } from '../lib/fake-actio.mjs';
import { both, open } from '../lib/screens.mjs';

const BOARD = '/ui/tasks/board';
const day = (offset) => new Date(Date.now() + offset * 86_400_000).toLocaleDateString('sv-SE', { timeZone: 'Asia/Tokyo' });
const old = (n, more) => actioTask(`old-${n}`, { pluginId: 'memoria', pluginRef: `memoria:${n}`, ...more });

const TASKS = [
  old(1, { title: '題名 <script>alert(1)</script>', description: '説明 & "引用"\n2 行目</textarea>', category: '開発, <b>&, 開発', deadline: day(-2) }),
  old(2, { title: '先のもの', deadline: `${day(3)}T09:30`, category: '学習', status: 'in_progress', creatorType: 'ai' }),
  old(3, { title: '期日なし' }), old(4, { title: '秒のある期日', deadline: `${day(5)}T03:04:05Z`, category: '学習' }),
  old(5, { title: '目標', kind: 'goal', category: '学習' }), old(6, { title: '済んだもの', status: 'done', deadline: '2026-01-05' }), old(7, { title: '済んだ目標', kind: 'goal', status: 'done' }),
  old(8, { title: '読めない期日', deadline: 'いつか' }), old(9, { title: '今日の終わり', deadline: `${day(0)}T23:59` }), ...Array.from({ length: 6 }, (_, i) => old(20 + i, { title: `押すもの ${i}` })),
];

function seed(db) {
  db.exec(`
    INSERT INTO repo_watch (provider, owner, name, html_url, sort_order) VALUES ('github', 'LUDIARS', 'Memoria', 'x', 1);
    INSERT INTO diary_entries (date, summary, notes, status) VALUES (date('now', '+9 hours'), '要約', '前のメモ', 'done');
  `);
}
const fixDiary = (row) => ({ ...row, notes: row.notes?.replace(/^\d\d:\d\d /gm, '<HH:MM> ') });
const withoutScreens = ({ id, ...row }) => (row.path.startsWith('/ui/') ? null : row);
const fixRow = (table, row) => (table === 'diary_entries' ? fixDiary(row) : table === 'app_http_errors' ? withoutScreens(row) : row);

const LOOKING = [
  open('/ui/tasks', { shows: ['data-load="/ui/tasks/board"', '読み込んでいます'] }), open('/ui/tasks?category=x&open=3', { shows: ['data-load="/ui/tasks/board?category=x&amp;open=3"'] }),
  both('GET', '/api/tasks?kind=all&limit=200', undefined, {
    path: BOARD,
    shows: ['題名 &lt;script&gt;', '説明 &amp; &quot;引用&quot;', '&lt;b&gt;&amp;', '期日未設定', '期限切れ', 'いつか', '09:30', '12:04', '進行中', '🎯 目標', '全カテゴリ<span class="count">14', '未分類<span class="count">10', '学習<span class="count">3', 'action="/ui/tasks/1/done"'],
    hides: ['<script>alert', '済んだもの'],
  }),
  open(`${BOARD}?menu=done`, { shows: ['済んだもの', '2026/1/5 (月)', '済んだ目標'], hides: ['先のもの', '/6/done', '期限切れ'] }), open(`${BOARD}?category=%E5%AD%A6%E7%BF%92`, { shows: ['先のもの', '#5'], hides: ['期日なし'] }), open(`${BOARD}?none=1`, { shows: ['期日なし'], hides: ['先のもの'] }),
  open(`${BOARD}?category=%3Ci%3E`, { shows: ['&lt;i&gt;<span class="count">0', '対象のタスクはありません'] }),
  open(`${BOARD}?open=1`, { shows: ['タスクを変更 #1', `name="due_at" value="${day(-2)}T00:00"`, '2 行目&lt;/textarea&gt;', 'value="LUDIARS/Memoria"', '今週末', '/ui/tasks/1/delete'] }), open(`${BOARD}?open=4`, { shows: [`value="${day(5)}T12:04"`] }), open(`${BOARD}?open=8`, { shows: ['name="due_at" value=""'] }), open(`${BOARD}?open=5`, { shows: ['目標を変更 #5', 'value="goal" selected'] }),
  open(`${BOARD}?open=new`, { shows: ['action="/ui/tasks/add"', 'value="todo" selected'] }), open(`${BOARD}?open=999`, { shows: ['class="detail" hidden'] }),
];

const EMPTY = { kind: 'task', title: '', due_at: '', shown_due_at: '', status: 'todo', category: '', details: '' };
const sent = { details: '', due_at: null, status: 'todo', kind: 'task', share_actio: false, category: null };
const add = (body, form, screen) => both('POST', '/api/tasks', { ...sent, ...body, creator_type: 'human' }, { path: '/ui/tasks/add', form: { ...EMPTY, ...form }, from: `${BOARD}?open=new`, shows: ['追加しました'], ...screen });
const save = (id, body, form, screen, note) => both('PATCH', `/api/tasks/${id}`, { ...sent, ...body }, { path: `/ui/tasks/${id}/save`, form: { ...EMPTY, ...form }, from: `${BOARD}?category=x&open=${id}`, shows: ['保存しました'], ...screen }, note);
const act = (method, path, body, screen) => both(method, `/api/tasks/${path}`, body, { form: { x: '1' }, from: BOARD, ...screen });
const { due_at: _, ...untouched } = sent;

const CHANGING = [
  add({ title: '足したもの', details: '1 行目\n2 行目', due_at: '2026-05-06T07:08', category: '開発, 学習' }, { title: ' 足したもの ', details: ' 1 行目\n2 行目 ', due_at: '2026-05-06T07:08', category: ' 開発, 学習 ' }),
  add({ title: '足した目標', kind: 'goal', status: 'doing' }, { title: '足した目標', kind: 'goal', status: 'doing' }, { from: '/ui/tasks', shows: ['足した目標', '進行中'] }),
  open('/ui/tasks/add', { form: { ...EMPTY, title: '  ' }, status: 400, shows: ['タスク内容を入力してください'] }),
  save(1, { title: '直した', due_at: '2026-07-08T09:10', details: 'あ', category: 'x' }, { title: '直した', due_at: '2026-07-08T09:10', shown_due_at: '2026-01-01T00:00', details: 'あ', category: 'x' }, { shows: ['直した', '2026/7/8 (水) 09:10'] }),
  save(1, { title: '直した' }, { title: '直した', due_at: '', shown_due_at: '2026-07-08T09:10' }, {}, '期日を消す'),
  // 前の画面は、触っていない期日も欄の形 (秒なし・日だけなら空) にして送る。ここは、送らないのと同じになることを確かめる
  both('PATCH', '/api/tasks/4', { ...untouched, title: '題名だけ', category: '学習' }, { path: '/ui/tasks/4/save', form: { ...EMPTY, title: '題名だけ', category: '学習', due_at: `${day(5)}T12:04`, shown_due_at: `${day(5)}T12:04` } }, '触っていない期日'),
  save(5, { title: '目標', kind: 'goal', status: 'done' }, { title: '目標', kind: 'goal', status: 'done' }), save(999, { title: 'x' }, { title: 'x' }, { status: 404, shows: ['id="failure"', 'not found'] }),
  act('PATCH', '2', { status: 'done' }, { path: '/ui/tasks/2/done', from: `${BOARD}?category=%E5%AD%A6%E7%BF%92&open=2`, shows: ['済みにしました'], hides: ['先のもの'] }), act('PATCH', '999', { status: 'done' }, { path: '/ui/tasks/999/done', status: 404 }),
  act('POST', '3/share/actio', undefined, { path: '/ui/tasks/3/share', from: `${BOARD}?open=3`, shows: ['もう Actio にあります', 'タスクを変更 #3'] }), act('POST', '999/share/actio', undefined, { path: '/ui/tasks/999/share', status: 404 }),
  open('/ui/tasks/3/delete', { form: { confirm: 'このタスクを削除しますか？' }, shows: ['このタスクを削除しますか？', 'はい'] }), act('DELETE', '3', undefined, { path: '/ui/tasks/3/delete', shows: ['削除しました'], hides: ['期日なし'] }), act('DELETE', '3', undefined, { path: '/ui/tasks/3/delete', status: 404 }),
  act('POST', 'categories', { name: '新しい/分類 %' }, { path: '/ui/tasks/categories/add', form: { name: ' 新しい/分類 % ' }, shows: ['カテゴリを追加しました', '新しい/分類 %<span class="count">0'] }), open('/ui/tasks/categories/add', { form: { name: ' ' }, status: 400, shows: ['カテゴリの名前を入力してください'] }),
  act('DELETE', `categories/${encodeURIComponent('新しい/分類')}`, undefined, { path: '/ui/tasks/categories/remove', form: { name: '新しい/分類' }, from: `${BOARD}?category=${encodeURIComponent('新しい/分類')}`, shows: ['一覧から外しました', '押すもの 0'] }),
];

const writes = (calls) => calls.filter(({ method }) => method !== 'GET');
const scenario = (options, requests) => async () => {
  const actio = await startActioPair(options, { ACTIO_API_TOKEN: 'token' });
  return { ...actio, requests, seed, fixRow, check: () => callDifferences(...actio.pair.map(({ calls }) => writes(calls))) };
};

export const setup = scenario({ tasks: TASKS }, [...LOOKING, ...CHANGING]);
export const variants = [
  { name: 'many', setup: scenario({ tasks: Array.from({ length: 230 }, (_, i) => old(i + 1, { status: i < 210 ? 'open' : 'done' })) }, [both('GET', '/api/tasks?kind=all&limit=200', undefined, { path: BOARD, shows: ['200 件までを出しています'] }), open(`${BOARD}?menu=done`, { shows: ['id="task-230"'], hides: ['件までを出しています'] })]) },
  { name: 'empty', setup: scenario({}, [open(BOARD, { shows: ['対象のタスクはありません'], hides: ['task-goals'] })]) },
  { name: 'down', setup: scenario({ answer: () => [503, { error: 'x' }] }, [both('GET', '/api/tasks?kind=all', undefined, { path: BOARD, status: 500, shows: ['id="failure"'] }), open('/ui/tasks', { shows: ['data-load'] })]) },
];
