// タスクを Actio へ取り次ぐ口・目標の記録・会話の控え・ほかのサービスからの知らせ。Actio は偽物 (lib/fake-actio.mjs)
import { actioTask, startActioPair } from '../lib/fake-actio.mjs';
import { makeRandom } from '../lib/samples.mjs';
import { refused } from '../lib/compare.mjs';

const TOKEN = 'actio-parity-token';
const old = (n, more) => actioTask(`old-${n}`, { pluginId: 'memoria', pluginRef: `memoria:${n}`, pluginPayload: { memoria: { created_at: `2020-01-0${n} 00:00:00` } }, ...more });

const TASKS = [
  actioTask('native', { title: 'Actio で作った', description: '説明', category: '開発, 学習' }),
  old(3, { title: '移してきた', deadline: '2026-01-05' }), old(9, { pluginPayload: {} }), old(4, { pluginPayload: { memoria: null }, status: 'blocked' }),
  actioTask('ai', { creatorType: 'ai', deadline: '2026-01-05T09:00' }), actioTask('ai-2', { creatorType: 'ai' }),
  actioTask('goal', { kind: 'goal', status: 'in_progress', title: '目標 😀' }), actioTask('goal-done', { kind: 'goal', status: 'done' }),
  actioTask('cancelled', { status: 'cancelled' }), actioTask('other-plugin', { pluginId: 'concordia', pluginRef: 'memoria:7' }), actioTask('odd-ref', { pluginId: 'memoria', pluginRef: 'memoria:7x' }),
  actioTask('番号/日本 語?', { title: '日本語の番号' }), Object.fromEntries(Object.entries(actioTask('summary')).filter(([key]) => !['description', 'category'].includes(key))),
];

export function seed(db) {
  db.exec(`
    INSERT INTO tasks (id, title) VALUES (3, '古い表 3'), (4, '古い表 4'), (30, '消されたもの');
    INSERT INTO repo_watch (provider, owner, name, html_url, sort_order) VALUES ('github', 'LUDIARS', 'Memoria', 'x', 2), ('github', 'a', 'b', 'x', 1);
    INSERT INTO diary_entries (date, summary, notes, status) VALUES (date('now', '+9 hours'), '要約', ' 前のメモ' || char(10) || '  ' || char(10), 'done');
    INSERT INTO goal_eval_logs (goal_id, date, status, evaluated_at) VALUES (34, '2026-01-02', 'todo', 'x'), (34, '2026-01-01', 'doing', 'x'), (3, '2026-01-03', 'done', 'x'), (999, '2026-01-03', 'done', 'x'), (3, '2025-12-31', 'done', 'x');
  `);
}

/** 日記のメモに入る「何時何分」だけを伏せる。Actio の失敗は、C++ 版だけが 502 */
export const fixRow = (table, row) => {
  if (table === 'app_http_errors' && row.path.startsWith('/api/tasks') && row.status === 502) return { ...row, status: 500 };
  return table === 'diary_entries' ? { ...row, notes: row.notes?.replace(/^\d\d:\d\d /gm, '<HH:MM> ') } : row;
};

/** Actio が使えないとき、Node 版は理由の無い 500、C++ 版は 502 と短い理由 */
export const failsWithReason = (item) => ({
  ...item,
  intendedReply: (node, cpp) => {
    if (node.status !== 500 || node.body !== 'Internal Server Error' || !/^\{"error":"(Actio|タスクの置き場所)[^"]+"\}$/.test(cpp.body)) return {};
    return { status: 502, headers: { ...node.headers, 'content-type': 'application/json' }, body: cpp.body };
  },
});

const list = (query = '') => ({ path: `/api/tasks${query}` });
const post = (body, note) => ({ method: 'POST', path: '/api/tasks', body, note });
const patch = (id, body, note) => ({ method: 'PATCH', path: `/api/tasks/${id}`, body, note });
const remove = (id) => ({ method: 'DELETE', path: `/api/tasks/${id}` });
const share = (id) => ({ method: 'POST', path: `/api/tasks/${id}/share/actio` });

/** 実際に呼ぶ側が送っている形。 */
const callers = [
  { ...list('?limit=200'), note: 'Concordia /mmtask' },
  { ...list('?limit=200&offset=0&kind=all'), headers: { accept: 'application/json' }, note: 'Genius' }, { ...list('?limit=200&offset=200&kind=all'), note: 'Genius の次のページ' },
  { ...list('?'), note: 'MCP list_tasks' }, { ...list('?status=doing&limit=5'), note: 'MCP list_tasks' },
  post({ title: 'MCP から', due_at: null, share_actio: false }, 'MCP create_task'), post({ title: 'MCP から 2', details: '詳しく', due_at: '2026-03-01T00:00:00Z', share_actio: true }, 'MCP create_task'),
  { method: 'POST', path: '/api/tasks/categories', body: { name: '買い物' }, note: '拡張' },
  post({ title: 'ほしいもの', details: 'https://shop.test/x', status: 'todo', creator_type: 'human', category: '買い物' }, '拡張のほしいもの'),
  post({ title: 'メモ', details: '', kind: 'task', creator_type: 'ai', due_at: null, category: 'memo', _skip_discord_notify: true }, 'Discord'),
  { ...list('?kind=goal&limit=200'), note: '目標の画面' }, { path: '/api/goal-evals?month=2026-01', note: '目標の画面' },
  patch(3, { title: '画面から', details: '', due_at: '2026-02-01T10:00', status: 'doing', kind: 'task', share_actio: true, category: 'a, b' }, '画面の編集'), patch(3, { status: 'done' }, '画面・Discord の完了'),
];

const lists = ['', '?kind=all', '?kind=x', '?kind=', '?status=todo', '?status=done&kind=all', '?status=x', '?limit=0', '?limit=-1', '?limit=abc', '?limit=2.7&kind=all', '?limit=1000&kind=all', '?offset=abc', '?offset=-3&limit=2', '?offset=1.5&limit=1.5&kind=all', '?offset=1e9', '?limit=2&offset=1&kind=all'].map(list);

const edits = [
  post({ title: '  前後の空白　', details: ' x ', status: 'x', kind: 'goal', creator_type: 'x', due_at: 5, category: '  c  ' }), post({ title: '目標に期日', kind: 'goal', status: 'done', due_at: '2026-05-05', share_actio: 'yes' }),
  post({ title: 12, details: null }), post({ title: '' }), post({ title: '   ' }), post({}), post('{'), post('[]'), post({ title: '空の期日', due_at: '', category: '' }),
  patch(3, { status: 'todo' }, '完了から戻す'), patch(3, {}, '変えるものが無い'), patch(3, { share_actio: false }, 'Actio へ送るものは無い'), patch(3, { category: null }, '残さない変更'), patch(3, { category: ' 空白 ' }),
  patch(3, { due_at: '' }), patch(3, { due_at: 5, title: 6, status: 'x', kind: 'x', category: 7 }), patch(3, '{'), patch(3, { kind: 'goal' }), patch(3, { title: '  目標の名前 ', status: 'done' }),
  patch(33, { due_at: '2026-01-05T09:00' }, '期日の無い AI のタスク'), patch(34, { status: 'done' }, '目標'), patch(32, { title: 'AI のタスクの題名' }), patch(32, { due_at: '2026-01-05T09:00' }, '同じ期日'), patch(32, { due_at: '2026-01-06' }, '期日を動かしたら人のもの'), patch(32, { status: 'done' }),
  patch(999, { title: 'x' }), patch('x', { title: 'x' }), patch(0, {}), patch(30, { title: 'Actio に無い' }), share(3), share(999), remove(4), remove(4), remove(999), remove(1.5), list('?kind=all'),
  { path: '/api/tasks/3', note: '1 件を読む口は無い' }, refused({ ...list(), headers: { origin: 'https://evil.example', host: 'evil.example' } }),
];

const categories = [
  { path: '/api/tasks/categories' }, { method: 'POST', path: '/api/tasks/categories', body: { name: '  足す ' } }, { method: 'POST', path: '/api/tasks/categories', body: { name: ' ' } }, { method: 'POST', path: '/api/tasks/categories', body: { name: 5 } },
  { method: 'POST', path: '/api/tasks/categories', body: '{' }, ...['学習', '無い'].map((name) => ({ method: 'DELETE', path: `/api/tasks/categories/${encodeURIComponent(name)}` })),
  // 名前の「%」は、C++ 版は 1 度だけ戻す。Node 版は 2 度戻すので、見比べない (tests/tasks_test.cpp)
];

const evaluations = ['?month=2025-12', '?month=', '?month=2026-01-03', '', '?month=%25'].map((query) => ({ path: `/api/goal-evals${query}` }));

const chat = (body) => ({ method: 'POST', path: '/api/external-chat/messages', body });
const chats = [
  chat({ source: 'claude-web', content: ' 本文 ', role: 'user', conversation_id: 'c1', metadata: { b: 1, a: ['x'] } }), chat({ content: 'x', role: 5, conversation_id: null, metadata: 'x' }), chat({ source: ' ', content: 5, metadata: [1] }), chat({ source: 'x', content: ' ' }), chat({}), chat('['),
  ...['?source=claude-web&limit=200', '', '?limit=1&offset=1', '?source=', '?limit=-1', '?offset=-1', '?limit=0'].map((query) => ({ path: `/api/external-chat/messages${query}` })),
];

const notify = (body, more) => ({ method: 'POST', path: '/api/notifications', body, ...more });
const base = { title: 'タスク完了', source: 'actio' };
const notices = [
  notify({ title: 'タスク完了', body: '見積もりを確定', url: '/tasks', source: 'actio', event: 'task.completed', task_id: 'task-1' }, { note: 'Actio' }), notify(base),
  ...['x'.repeat(200), 'x'.repeat(201), '😀'.repeat(100), '😀'.repeat(101), ' ', 5, null].map((title) => notify({ ...base, title })),
  ...['', 'x'.repeat(2000), 'x'.repeat(2001), 5, null].map((text) => notify({ ...base, body: text })),
  ...['/', '//evil.test', '', 'x', 'javascript:alert(1)', 'https://a.test/x', 'HTTP://a.test', 'ftp://a.test', 'https://', null, 5].map((url) => notify({ ...base, url })),
  ...['', 'x'.repeat(128), 'x'.repeat(129), 'あ'.repeat(128), 5, null].map((tag) => notify({ ...base, tag })),
  ...['', 'a b', 'あ', 'x'.repeat(128), 'x'.repeat(129), 'A.z_0:-', 5, null].flatMap((label) => [notify({ ...base, source: label }), notify({ ...base, event: label }), notify({ ...base, task_id: label }), notify({ ...base, request_id: label })]),
  notify({ ...base, request_id: 'once' }), notify({ ...base, title: '出し直し', request_id: 'once' }),
  notify({ title: 'x' }), notify([]), notify('null'), notify('{'), notify(''), notify(base, { headers: { host: 'evil.example' } }), notify(base, { headers: { origin: 'https://evil.example' } }),
];

export const requests = [...callers, ...lists, ...edits, ...categories, ...evaluations, ...chats, ...notices];

export const setup = () => startActioPair({ tasks: TASKS }, { ACTIO_API_TOKEN: TOKEN });

const everyRoute = [
  list(), post({ title: 'x' }), post({ title: '' }), patch(3, { title: 'x' }), remove(3), share(3), categories[0], categories[1], categories[2], categories[5], { path: '/api/goal-evals?month=2026-01' }, { path: '/api/external-chat/messages' },
].map(failsWithReason);
/** Actio がいつも同じ答えを返す場面。 */
const always = (name, ...answer) => ({ name, seed, requests: everyRoute, setup: () => startActioPair({ answer: () => answer }) });
const listed = (name, ...tasks) => ({ name, seed, requests: everyRoute, setup: () => startActioPair({ tasks }) });
const configured = (name, env) => ({ name, seed, requests: everyRoute, setup: undefined, env });

const DATE_LETTERS = [...'0123456789-:T. Z+'];
function randomDates() {
  const random = makeRandom(11);
  const text = () => random.pick([() => null, () => `2026-0${1 + random.int(3)}-01`, () => Array.from({ length: random.int(4) }, () => random.pick(DATE_LETTERS)).join('')])();
  return Array.from({ length: 400 }, (_, i) => actioTask(`r${i}`, { deadline: text(), createdAt: text() ?? '', status: random.pick(['open', 'done']) }));
}

export const variants = [
  configured('not-configured', {}), configured('empty-url', { ACTIO_URL: '' }), configured('bad-url', { ACTIO_URL: 'actio' }), configured('not-http', { ACTIO_URL: 'ftp://127.0.0.1/' }), configured('credentials-in-url', { ACTIO_URL: 'http://user:pass@127.0.0.1:9/' }),
  configured('unreachable', { ACTIO_URL: 'http://127.0.0.1:9' }),
  // 番号の表は、Node 版では初めて Actio を使うときに作られる。ここでは使われないので、取っておく番号の無い DB で比べる
  { ...configured('unknown-backend', { ACTIO_URL: 'http://127.0.0.1:9', MEMORIA_TASK_BACKEND: 'x' }), seed: undefined },
  ...[401, 404, 500, 503].map((status) => always(`status-${status}`, status, { error: 'x' })), always('redirect', 302, '', { location: '/login' }), always('not-json', 200, '<html>'), always('no-body', 200, ''), always('other-shape', 200, { items: 5, tasks: {}, task: null }), always('null', 200, 'null'),
  listed('null-task', null), listed('numeric-id', actioTask(5)), listed('unknown-status', actioTask('a', { status: 'todo' })), listed('zero-old-id', actioTask('a', { pluginId: 'memoria', pluginRef: 'memoria:0' })), listed('huge-old-id', actioTask('a', { pluginId: 'memoria', pluginRef: 'memoria:99999999999999999999' })),
  listed('same-old-id', old(3), old(3, { id: 'twin' })), listed('no-times', { id: 'a', title: 'x', status: 'open' }), listed('two-without-times', { id: 'a', title: 'x', status: 'open' }, { id: 'b', title: 'y', status: 'open' }),
  { name: 'order', seed: undefined, requests: [list('?kind=all&limit=200'), list('?kind=all&limit=200&offset=200')], setup: () => startActioPair({ tasks: randomDates() }) },
  { name: 'base-path', seed, requests: [list(), list('?kind=all')], setup: async () => { const outside = await startActioPair({ tasks: TASKS }); return { ...outside, envs: outside.envs.map(({ ACTIO_URL }) => ({ ACTIO_URL: `${ACTIO_URL}/some/path?x=1` })) }; } },
];
