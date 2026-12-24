// 見比べる画像の材料: LLM (使用量・契約の残り) と本。中身は全部、作り物
import { createServer } from 'node:http';
import { once } from 'node:events';

const DAY_MS = 86_400_000;
const day = (daysAgo) => new Date(Date.now() - daysAgo * DAY_MS + 9 * 3_600_000).toISOString().slice(0, 10);
const at = (daysAgo) => new Date(Date.now() - daysAgo * DAY_MS).toISOString();

function llm(db) {
  const row = (id, more) => ({
    provider: 'claude-code', response_id: `r${id}`, session_id: `s${id % 9}`, family_id: `session-0123456789-${id % 9}`, is_origin: 1, source_path: '/sample.jsonl', occurred_at: at(id % 40), occurred_ms: Date.now() - (id % 40) * DAY_MS, usage_date: day(id % 40), model: 'claude-opus-5-5', effort: 'high',
    project_key: 'engine', project_name: 'sample-engine', project_source: 'git-repository', input_tokens: 1200 + id * 31, cache_read_tokens: 180_000 + id * 997, cache_write_5m_tokens: 4000, cache_write_1h_tokens: 0, cache_write_unknown_tokens: 0, output_tokens: 900 + id * 7,
    cost_usd: 0.21, cost_input_usd: 0.02, cost_cache_read_usd: 0.09, cost_cache_write_usd: 0.03, cost_output_usd: 0.07, cost_basis: '定価', codex_credits: null, price_version: '2026-09-29', imported_at: at(0), ...more,
  });
  const other = { provider: 'codex-cli', model: 'gpt-sample', project_key: 'notes', project_name: 'sample-notes', codex_credits: 1.5, cost_usd: 0.08 };
  const unknown = { model: 'sample-unknown', project_key: null, project_name: null, project_source: null, cost_usd: null, cost_input_usd: null, cost_cache_read_usd: null, cost_cache_write_usd: null, cost_output_usd: null };
  for (let id = 0; id < 400; id += 1) {
    const one = row(id, id % 5 === 0 ? other : id % 23 === 0 ? unknown : {});
    db.prepare(`INSERT INTO llm_usage_responses (${Object.keys(one).join(', ')}) VALUES (${Object.keys(one).map((name) => `@${name}`).join(', ')})`).run(one);
  }
  const snapshot = db.prepare("INSERT INTO llm_inventory_snapshots (snapshot_date, captured_at, skill_count, memory_count, genius_card_count, judgment_log_count, local_llms_json, source_errors_json) VALUES (?, ?, ?, ?, ?, ?, ?, '[]')");
  snapshot.run(day(1), at(1), 41, 120, 310, 88, '[]'); snapshot.run(day(0), at(0), 43, 120, 322, 85, JSON.stringify([{ configuredModel: 'sample-local', available: true, models: [{ id: 'sample-local' }, { id: 'sample-small' }] }]));
}

function books(db) {
  const add = db.prepare("INSERT INTO books (title, title_key, authors_json, publisher, published_on, rating, review, tags_json, read_on, source, created_at, updated_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, 'manual', ?, ?)");
  [['見本の図形学', ['見本 花子'], '見本書房', '2025-04', 5, '図が多くて分かりやすい。\n3 章の説明がとくに良い。', ['技術', '図解'], '2026-11-02'], ['見えない部屋 3', ['見本 次郎', '試し 三郎'], '試し文庫', '2024', 4, null, ['小説'], null], ['とても長い題名の本 — 副題まで入れると札の幅に収まらないときの見え方を確かめるためのもの', [], null, null, 4, null, [], null]].forEach(([title, authors, publisher, published, rating, review, tags, readOn], index) => {
    add.run(title, title, JSON.stringify(authors), publisher, published, rating, review, JSON.stringify(tags), readOn, at(index), at(index));
  });
  const release = db.prepare("INSERT INTO book_new_releases (watch_kind, watch_value, title, title_key, authors_json, published_on, url, source, found_at) VALUES (?, ?, ?, ?, ?, ?, 'https://books.example.test/1', 'openbd', ?)");
  release.run('author', '見本 花子', '見本の図形学 応用編', '応用編', '["見本 花子"]', day(-20), at(0)); release.run('series', '見えない部屋', '見えない部屋 4', '4', '["見本 次郎"]', day(3), at(0));
  const suggestion = db.prepare("INSERT INTO book_suggestions (title, title_key, authors_json, url, origin, reason, rating, score, generated_at) VALUES (?, ?, ?, 'https://books.example.test/2', ?, ?, ?, 1, ?)");
  suggestion.run('光の計算入門', '光', '["例 四郎"]', 'llm', '図の多い技術書を好むため。基礎から順に読める。', null, at(0)); suggestion.run('静かな島', '島', '["例 五郎"]', 'google_rating', '読んだ小説と同じ著者の、評判の良い本。', 4.4, at(0));
}

export function seed(db) {
  llm(db);
  books(db);
}

/** 契約の残りは、Concordia の代わりが答える */
export async function setup() {
  const points = Array.from({ length: 200 }, (_, index) => {
    const ts = Math.floor(Date.now() / 1000) - (200 - index) * 3000;
    return ['claude-code', 'codex-cli'].map((provider) => ({ ts, provider, plan: provider === 'claude-code' ? 'max' : null, used5hPct: (index * 9) % 100, usedWeeklyPct: index > 60 && index < 70 ? null : (index * 0.4) % 60, reset5hAt: ts + 7200, resetWeeklyAt: ts + 300_000 }));
  }).flat();
  const server = createServer((req, res) => res.writeHead(200, { 'content-type': 'application/json' }).end(JSON.stringify({ points })));
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return { env: { CONCORDIA_URL: `http://127.0.0.1:${server.address().port}`, GENIUS_URL: 'http://127.0.0.1:9' }, stop: async () => { server.closeAllConnections(); server.close(); } };
}

const settle = { clicks: ['.tab[data-tab="llm"]'] };
export const pages = [{ name: 'llm', path: '/ui/llm', ...settle }, { name: 'books', path: '/ui/books', clicks: ['.tab[data-tab="books"]'] }];
