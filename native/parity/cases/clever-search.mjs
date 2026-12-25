// 横断検索: 手元の記録の写し (表のトリガーが作る) と、偽の Actio のタスクをまとめて探す
import { actioTask, startActioPair } from '../lib/fake-actio.mjs';
import { makeRandom } from '../lib/samples.mjs';

const WORDS = ['量子', 'もつれ', 'Memoria', 'MEMORIA', 'ｍｅｍｏｒｉａ', '検索', 'けんさく', '100%', 'a_b', 'c\\d', '"引用"', '😀', '👨‍👩‍👧', 'カフェ', 'ｶﾌｪ', 'Straße', 'İstanbul', 'ab', 'x', '日記', '　', '\n', '株式会社', '㍿', 'todo', 'doing'];

function makeText(random, length) {
  return Array.from({ length }, () => random.pick(WORDS)).join(random.pick(['', ' ', ' ', '。']));
}

export function seed(db) {
  const random = makeRandom(7);
  const date = () => random.pick([() => `2026-0${1 + random.int(9)}-1${random.int(10)} 0${random.int(10)}:00:00`, () => `2026-0${1 + random.int(9)}-1${random.int(10)}T0${random.int(10)}:00:00.${random.int(1000)}Z`, () => `2025-1${random.int(3)}-0${1 + random.int(9)}`, () => 'いつか', () => '2026/1/5 T'])();
  const text = (length = 12) => makeText(random, random.int(length));
  const insert = (sql, count, values) => { const statement = db.prepare(sql); for (let i = 0; i < count; i += 1) statement.run(...values(i)); };
  db.transaction(() => {
    insert("INSERT INTO bookmarks (url, title, html_path, summary, memo, created_at, updated_at, status) VALUES (?, ?, ?, ?, ?, ?, ?, 'done')", 60, (i) => [`https://a.test/${i}`, text(4), `${i}.html`, text(200), text(), date(), date()]);
    insert('INSERT INTO activity_events (kind, occurred_at, source, ref_id, content) VALUES (?, ?, ?, ?, ?)', 80, (i) => [random.pick(['git_commit', 'task_done']), date(), random.pick(['Memoria', null]), `r${i}`, text(300)]);
    insert('INSERT INTO external_chat_messages (source, role, content, received_at) VALUES (?, ?, ?, ?)', 40, () => ['gemini-web', 'user', text(80), date()]);
    insert('INSERT INTO diary_entries (date, summary, notes, status, updated_at) VALUES (?, ?, ?, ?, ?)', 28, (i) => [`2026-02-${String(i + 1).padStart(2, '0')}`, text(100), text(), 'done', date()]);
    insert('INSERT INTO dictionary_entries (term, definition, updated_at) VALUES (?, ?, ?)', 30, (i) => [`${text(3)}${i}`, text(), date()]);
    insert('INSERT INTO implementation_notes (title, product, good_points) VALUES (?, ?, ?)', 10, () => [text(5), 'Memoria', text()]);
    insert('INSERT INTO tasks (title, details) VALUES (?, ?)', 5, () => ['手元に残った古いタスク 量子', 'Memoria']);
    insert('INSERT INTO clever_search_sources (source_type, source_id, report_category, title, content, occurred_at) VALUES (?, ?, ?, ?, ?, ?)', 3, (i) => ['error_log', `e${i}`, i ? 'development' : 'そのほか', '', ' ', date()]);
  })();
  db.exec(`
    INSERT INTO clever_search_reports (id, query, normalized_query, total_hits, report_json, search_elapsed_ms, created_at) VALUES
      (100, 'Old', 'old', 1, '{"version":1,"query":"Old","categories":[],"x":"\\ud83d"}', 3, '2026-01-01'), (101, 'new form', 'new form', 1, '{"version":2,"categories":[]}', 3, '2026-01-02'),
      (103, 'no list', 'no list', 1, '{"version":1}', 3, '2026-01-02');
  `);
}

const random = makeRandom(8);
const TASKS = Array.from({ length: 30 }, (_, i) => actioTask(`t${i}`, {
  title: makeText(random, 3) || 'x', description: random.pick([null, '', makeText(random, 60)]), category: random.pick([null, '量子, 学習']), kind: random.pick(['task', 'goal']), creatorType: random.pick(['ai', 'human']),
  status: random.pick(['open', 'in_progress', 'done']), updatedAt: `2026-0${1 + random.int(9)}-01T00:00:00.000Z`,
}));

// 代表は乱数で選ぶので、5 件を超えるときは数だけを比べる。かかった時間は 0 にする
function steadyReport(report) {
  if (!report?.categories) return report;
  const categories = report.categories.map((category) => (category.count > 5 ? { ...category, representatives: category.representatives.length } : category));
  return { ...report, categories, ...('searchElapsedMs' in report ? { searchElapsedMs: 0 } : {}) };
}
const steady = (text) => {
  const body = JSON.parse(text);
  if (body.report) return JSON.stringify({ ...body, retrievalElapsedMs: 0, report: steadyReport(body.report) });
  return JSON.stringify(body.items ? { items: body.items.map((item) => ({ ...item, searchElapsedMs: 0 })) } : body);
};
export const fixRow = (table, row) => (table === 'clever_search_reports' && row.report_json.includes('"unavailable"') ? null : table === 'clever_search_reports' && row.id > 103 ? { ...row, search_elapsed_ms: 0, report_json: steadyReport(JSON.parse(row.report_json)) } : row);

const ask = (query, more) => ({ method: 'POST', path: '/api/clever-search', body: { query, ...more }, rewrite: steady });
const bad = (body) => ({ method: 'POST', path: '/api/clever-search', body });
const get = (path) => ({ path: `/api/clever-search/reports${path}`, rewrite: steady });

const queries = [
  '量子', '  量子　もつれ ', 'Memoria', 'ＭＥＭＯＲＩＡ', 'memoria 検索 もつれ', '100%', 'a_b', 'c\\d', '"引用"', '"', '😀', '👨‍👩‍👧', 'かふぇ', 'カフェ カフェ', 'straße', 'İstanbul', 'ab', 'x', '㍿', '株式会社', 'AND OR NOT', 'もつれ*', 'もつ', '無い言葉', '日記 2026-02', 'todo', 'goal', 'gemini-web', 'https://a.test/1', '古いタスク', 'NEAR(量子 検索)', '-', "'", 'a.test/5', 'git_commit',
];

const requests = [
  ...queries.flatMap((query) => [ask(query), ask(query.toLowerCase())]), ask('量子', { refresh: true }), ask('量子', { refresh: false }),
  bad({}), bad({ query: 5 }), bad({ query: null }), bad({ query: '' }), bad({ query: ' 　 ' }), bad({ query: 'x'.repeat(121) }), bad({ query: '㍿'.repeat(31) }), bad({ query: '😀'.repeat(121) }), ask('😀'.repeat(120)), bad({ query: 'x', refresh: 1 }), bad({ query: 'x', refresh: null }), bad('['), bad('null'), bad([]),
  ask('OLD'), ask('new form'), ask('no list'),
  ...['', '?limit=3', '?limit=100', '?limit=101', '?limit=0', '?limit=', '?limit=03', '?limit=1.0', '?limit=-1', '?limit=x', '/100', '/101', '/103', '/104', '/105', '/999', '/0', '/-1', '/1.5', '/x', '/1e2', '/99999999999999999999'].map(get),
  { path: '/api/clever-search/reports', headers: { host: 'evil.example' } }, { ...bad({ query: 'x' }), headers: { origin: 'https://evil.example' } },
].map((item) => ({ ...item, rewrite: item.rewrite ? (text) => (text.startsWith('{') ? item.rewrite(text) : text) : undefined }));

export const setup = async () => ({ ...await startActioPair({ tasks: TASKS }), requests });
export const variants = [
  // Actio に届かないとき、Node 版は 500、C++ 版は手元の記録だけで答える。
  // 手元の古いタスクの番号は、Node 版では初めて Actio を使うときに取っておかれる。ここでは使われないので、古いタスクの無い DB で比べる
  { name: 'no-actio', setup: undefined, seed: (db) => { seed(db); db.exec('DELETE FROM tasks'); }, requests: [{ ...ask('量子'), onlyNative: ({ status, body }) => status === 200 && JSON.parse(body).report.unavailable[0] === 'task' }, ask('old'), get('')].map((item) => ({ ...item, rewrite: (text) => (text.startsWith('{') ? steady(text) : text) })) },
];
