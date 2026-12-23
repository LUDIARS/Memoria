// おすすめ: 履歴・参考にならない印・始めと取り消し。作る中身 (LLM への依頼) は C3 で比べる
const RUNS = `
  INSERT INTO recommendation_runs (id, started_at, finished_at, status, error, agent_logs_json, results_json, model_sonnet, model_opus, duration_ms, result_count) VALUES
    (1, '2026-01-01 00:00:00', '2026-01-01 00:01:00', 'done', NULL, '{"agents":[],"synthesis":{"input_agent_count":0,"output":"x"}}', '[{"title":"古い"}]', 'sonnet', 'opus[1m]', 60000, 1),
    (2, '2026-01-03 00:00:00', '2026-01-03 00:01:00', 'done', NULL, '{oops', '[{"title":"新しい","url":"https://a.test/","score":1.50}]', 'sonnet', 'opus[1m]', 60000, 1),
    (3, '2026-01-04 00:00:00', '2026-01-04 00:01:00', 'error', '失敗', NULL, NULL, NULL, NULL, 5, NULL),
    (4, '2026-01-02 00:00:00', NULL, 'done', NULL, NULL, '{"not":"array"}', NULL, NULL, NULL, NULL);
`;
export const seed = (db) => db.exec(RUNS);

const mark = (body, extra = {}) => ({ method: 'POST', path: '/api/recommendations/not-useful', body, ...extra });
const start = (body, extra = {}) => ({ method: 'POST', path: '/api/recommendations/run', body, ...extra });
const cancel = { method: 'POST', path: '/api/recommendations/cancel' };
const latest = { path: '/api/recommendations' };
const good = { title: ' 題名 ', url: ' https://a.test/x ', reason: '\u3000もう読んだ\n' };

export const requests = [
  latest,
  mark(good), mark({ ...good, title: '直した題名', reason: 'やはり不要' }), mark({ ...good, url: 'https://b.test/😀' }),
  mark({ ...good, url: 'ftp://a.test/' }), mark({ ...good, url: 'a.test' }), mark({ ...good, title: ' ' }), mark({ ...good, reason: 5 }), mark({}), mark('null'), mark('壊れた'),
  mark({ ...good, title: '😀'.repeat(150) }), mark({ ...good, title: `${'😀'.repeat(150)}a` }), mark({ ...good, url: `https://a.test/${'a'.repeat(1985)}` }),
  mark({ ...good, url: `https://a.test/${'a'.repeat(1986)}` }), mark({ ...good, reason: 'あ'.repeat(1000) }), mark({ ...good, reason: 'あ'.repeat(1001) }),
  latest,
  ...['', '?limit=2', '?limit=0', '?limit=-1', '?limit=x', '?limit=1.5'].map((query) => ({ path: `/api/recommendations/runs${query}` })),
  ...['1', '2', '3', '4', '99', '1.0', '1.5', '0', '-1', 'x', 'Infinity'].map((id) => ({ path: `/api/recommendations/runs/${id}` })),
  cancel,
];

const settings = (rows) => (db) => {
  for (const [key, value] of Object.entries(rows)) db.prepare('INSERT INTO app_settings (key, value) VALUES (?, ?)').run(key, value);
};
const unavailable = (name, rows) => ({ name, seed: (db) => { seed(db); settings(rows)(db); }, requests: [latest, start({}), start({ force: true })] });
// 途中のまま残った行がある
const stuck = (db) => { seed(db); db.exec("INSERT INTO recommendation_runs (id, started_at, status) VALUES (8, datetime('now', '-1 hour'), 'running'), (9, datetime('now', '-2 hours'), 'running')"); };
const timed = (_table, row) => { if ('duration_ms' in row && row.status === 'cancelled') row.duration_ms = '<time>'; return row; };
export const variants = [
  unavailable('no-agent', { 'llm.recommendation_agent.provider': 'algorithm' }),
  unavailable('no-synthesis', { 'llm.recommendation_synthesize.provider': 'algorithm' }),
  unavailable('no-key', { 'llm.recommendation_synthesize.provider': 'openai' }),
  { name: 'stuck', seed: stuck, fixRow: timed, requests: [latest, start({}), start('null'), start(''), start({ force: 'yes' }), start({ force: false }), cancel, cancel, latest] },
  {
    // 始めた回の中身は C3。ここでは、前の回の取り消しと、応答だけを比べる
    name: 'force', seed: stuck, env: { MEMORIA_CLAUDE_BIN: '/nonexistent/claude' },
    fixRow: (table, row) => (table === 'recommendation_runs' && row.id > 9 ? { id: row.id } : timed(table, row)),
    requests: [start({ force: true }), start({ force: 'true' }), start({ force: 1 })],
  },
];
