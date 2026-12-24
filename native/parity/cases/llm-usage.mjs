// LLM の使用量: CLI が残した記録の読み取り・料金・集計・手元の道具の数・契約の残量
import { execFileSync } from 'node:child_process';
import { appendFileSync, copyFileSync, mkdirSync, mkdtempSync, rmSync, symlinkSync, utimesSync, writeFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { once } from 'node:events';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';

import { makeRandom } from '../lib/samples.mjs';

const HOUR_MS = 3_600_000;
const DAY_MS = 24 * HOUR_MS;
const NOW = Date.now();
// 日本時間の今日の正午。日付の境目で結果が割れないように、行の時刻はここから数える
const NOON = Math.floor((NOW + 9 * HOUR_MS) / DAY_MS) * DAY_MS + 3 * HOUR_MS;
const jstDay = (daysAgo) => new Date(NOON - daysAgo * DAY_MS + 9 * HOUR_MS).toISOString().slice(0, 10);

const CLAUDE_MODELS = ['claude-opus-5-5', 'claude-opus-5-5[1m]', 'us.anthropic.claude-sonnet-4-5-20250929-v1:0', 'anthropic.claude-haiku-3-5', 'Claude-Fable-5-1', ' claude-haiku-4-5-20251001 ', 'claude-opus-4-1-v2', 'opus', 'glm-9', 'claude-sonnet-5[a][b]', 'claude-mythos-5', 'europe.anthropic.claude-opus-5', '', null, 5, 'constructor-x', '日本'];
const CODEX_MODELS = ['gpt-6-sol', '5.3-codex', 'openai/gpt-5.6-luna-2026-07-01', 'GPT-6-Astra', 'gpt-5-codex', 'gpt-5.6-terra', 'gpt-5.5', '', null];
const COUNTS = [0, 1, 7, 1234, 98_765, 1_000_003, 12.9, -5, null, '12', undefined, 3];

/** ホームと、その中の記録。両方の本体が同じものを読む */
function makeHome() {
  const home = mkdtempSync(join(tmpdir(), 'memoria-usage-'));
  const random = makeRandom(77);
  let written = 0;
  // 同じ時刻のファイルが並ぶと順番が名前で決まるので、いくつかはわざと揃える
  const put = (path, text, ageMs = DAY_MS / 2) => {
    const full = join(home, path);
    mkdirSync(dirname(full), { recursive: true });
    writeFileSync(full, text);
    const at = (NOW - ageMs - (written % 3 === 0 ? 0 : written * 1000)) / 1000 + (written % 2) * 0.123456;
    utimesSync(full, at, at);
    written += 1;
    return full;
  };

  const repos = join(home, 'work');
  const git = (cwd, ...args) => execFileSync('git', ['-c', 'user.name=x', '-c', 'user.email=x@x.test', ...args], { cwd, stdio: 'ignore' });
  for (const name of ['Alpha', 'Beta 二']) {
    mkdirSync(join(repos, name, 'src', 'deep'), { recursive: true });
    git(join(repos, name), 'init');
    git(join(repos, name), 'commit', '--allow-empty', '-m', 'x');
  }
  git(join(repos, 'Alpha'), 'worktree', 'add', '-b', 'side', join(repos, '.wt-alpha-1'));
  put('work/broken/.git', 'gitdir: nowhere\nmore');
  put('work/plain-gitdir/.git', '  gitdir:   ./elsewhere \n');
  put('work/odd-marker/.git', 'x');
  put('work/no-repo/file', 'x');
  symlinkSync(join(repos, 'Alpha'), join(repos, 'linked'));
  const CWDS = [join(repos, 'Alpha'), `${join(repos, 'Alpha', 'src', 'deep')}/`, join(repos, 'Alpha', 'src', '..', '..', 'Beta 二'), join(repos, '.wt-alpha-1'), join(repos, 'broken'), join(repos, 'plain-gitdir'), join(repos, 'odd-marker'), join(repos, 'no-repo'),
    join(repos, 'linked', 'src'), join(repos, 'gone'), 'C:\\Users\\X\\Repo', 'relative/path', '/', '', null];
  const policy = (...lines) => `前置き\n[Cc policy update]\n${lines.join('\n')}\n[Cc policy revision: 3]\n後ろ`;
  const DECLARATIONS = [
    policy(`projectRoot: ${join(repos, 'Beta 二', 'src')}`), policy('projectRoot:\tC:\\Users\\X\\Repo\\'), policy('projectRoot: c:/users/x/repo'), policy('projectRoot: D:\\Ars\\.wt-x'), policy('repo: /srv/Tools/'), policy('repo: Memoria'), policy('projectRoot:', 'repo: /srv/After'),
    policy('projectRoot:   ', 'repo: /srv/After'), policy('前版の対象固有案内は無効'), policy('前版の対象固有案内は無効', ` projectRoot: /srv/Indented`, 'projectRoot: /srv/一つ目\r', 'projectRoot: /srv/二つ目'), policy('projectRoot: /'), 'x[Cc policy update]\nprojectRoot: /srv/Inline',
    '[Cc policy update]\nrepo: /srv/A\n[Cc policy update]\nrepo: /srv/B', '[Cc policy update][Cc policy revision: 1]\nrepo: /srv/Late', 'ただの文 projectRoot: /srv/Prose',
  ];

  const tokens = () => random.pick(COUNTS);
  let clock = 0;
  const stamp = () => { clock += random.int(40) * 60_000; return new Date(NOON - random.int(12) * DAY_MS + (clock % DAY_MS) - 12 * HOUR_MS).toISOString(); };
  const claudeUsage = () => ({
    input_tokens: tokens(), cache_read_input_tokens: tokens(), cache_creation_input_tokens: tokens(), output_tokens: tokens(),
    ...random.pick([{}, {}, { cache_creation: { ephemeral_5m_input_tokens: tokens(), ephemeral_1h_input_tokens: tokens() } }, { cache_creation: null }, { cache_creation: [] }]),
  });
  const userRow = (more = {}) => ({ type: 'user', message: { role: 'user', content: random.pick([random.pick(DECLARATIONS), [{ type: 'text', text: ` ${random.pick(DECLARATIONS)} ` }, null, 'x', { text: 5 }], [{ type: 'text', text: 'こんにちは' }], 5]) }, ...more });

  function claudeSession(id, count, agent = null) {
    const rows = [];
    for (let index = 0; index < count; index += 1) {
      if (random.int(6) === 0) rows.push(userRow({ cwd: random.pick(CWDS), sessionId: id }));
      if (random.int(12) === 0) rows.push(random.pick(['', '{"type":"assist', 'null', '[1]', '5', '"x"', '{"message":null}', '{"message":{"usage":[]}}', '\ufeff{"cwd":"/x"}', `{"cwd":"/a"}{"cwd":"/b"}`]));
      if (random.int(8) === 0) rows.push({ type: 'mode', effort: random.pick(['high', ' low ', '', 5]) });
      const base = {
        type: 'assistant', sessionId: random.pick([id, id, id, undefined, ` ${id} `]), timestamp: random.pick([stamp(), stamp(), stamp(), stamp(), 'x', null]), uuid: `u${id}-${index}`, requestId: random.pick([undefined, `req-${id}-${index}`]),
        ...random.pick([{}, { cwd: random.pick(CWDS) }]), ...(agent ? { isSidechain: true, agentId: agent } : random.pick([{}, { isSidechain: 'true', agentId: 'zz' }])), ...random.pick([{}, {}, { perTurnEffort: 'max' }]),
      };
      // 本文に U+2028 は入れない: Node 24 の readline はそこで行を割り、その記録を落とす (C++ 版は読む。llm_usage_test.cpp)
      const message = { id: random.pick([`msg-${id}-${index}`, `msg-${id}-${index}`, `msg-${id}-${index}`, undefined, '']), model: random.int(20) === 0 ? '<synthetic>' : random.pick(CLAUDE_MODELS), usage: claudeUsage(), content: [{ type: 'text', text: '行\nの区切り' }] };
      rows.push({ ...base, message });
      // 流れてくる途中の行: 同じ番号で、出力だけが増えていく。時刻が前後することもある
      for (let more = random.int(3); more > 0; more -= 1) {
        rows.push({ ...base, timestamp: random.pick([base.timestamp, stamp()]), message: { ...message, model: random.pick([message.model, 'claude-opus-5']), usage: { ...message.usage, output_tokens: tokens() } } });
      }
    }
    return rows.map((row) => (typeof row === 'string' ? row : JSON.stringify(row))).join(random.pick(['\n', '\r\n'])) + random.pick(['\n', '', '\n{"type":"assistant","message":{"id":"partial"']);
  }

  function codexSession(id, count) {
    const rows = [{ type: 'session_meta', payload: { id, cwd: random.pick(CWDS) } }, { type: 'turn_context', payload: null }, { type: 'event_msg', payload: { type: 'token_count', info: null } }];
    let total = { input_tokens: 0, cached_input_tokens: 0, output_tokens: 0 };
    for (let index = 0; index < count; index += 1) {
      if (random.int(3) === 0) rows.push({ type: 'turn_context', payload: { model: random.pick(CODEX_MODELS), ...random.pick([{}, { effort: 'high' }, { reasoning_effort: 'low' }, { effort: '', reasoning_effort: 'medium' }]), ...random.pick([{}, { cwd: random.pick(CWDS) }]) } });
      if (random.int(6) === 0) rows.push({ type: 'response_item', payload: { type: 'message', role: random.pick(['user', 'user', 'assistant']), content: [{ type: 'input_text', text: random.pick(DECLARATIONS) }] } });
      if (random.int(15) === 0) total = { input_tokens: 5, cached_input_tokens: 0, output_tokens: 1 }; // 数え直し
      total = { input_tokens: total.input_tokens + random.int(9000), cached_input_tokens: total.cached_input_tokens + random.int(5000), output_tokens: total.output_tokens + random.pick([0, random.int(800)]) };
      const event = { type: 'event_msg', timestamp: random.int(15) === 0 ? null : stamp(), payload: { type: 'token_count', info: { total_token_usage: { ...total, reasoning_output_tokens: 5 } } } };
      rows.push(event);
      if (random.int(4) === 0) rows.push(event); // 増えていない知らせ
    }
    return rows.map((row) => JSON.stringify(row)).join('\n');
  }

  const projects = '.claude/projects';
  for (let index = 0; index < 9; index += 1) {
    const id = `session-${index}`;
    const path = `${projects}/p${index % 3}/${id}.jsonl`;
    const text = claudeSession(id, 30);
    put(path, text, random.int(9) * DAY_MS);
    // 続きから始めた会話には、前の会話の行がそのまま写っている
    if (index % 3 === 0) put(`${projects}/p${index % 3}/fork-${index}.jsonl`, `${text}\n${claudeSession(`fork-${index}`, 5)}`, random.int(5) * DAY_MS);
    if (index % 2 === 0) put(`${projects}/p${index % 3}/${id}/subagents/agent-a${index}.jsonl`, claudeSession(id, 8, `a${index}`), random.int(5) * DAY_MS);
  }
  put(`${projects}/p0/UPPER.JSONL`, claudeSession('UPPER', 3));
  put(`${projects}/p0/old.jsonl`, claudeSession('old', 5), 30 * DAY_MS);
  put(`${projects}/p0/empty.jsonl`, '');
  put(`${projects}/p0/notes.txt`, claudeSession('notes', 2));
  put(`${projects}/p0/memory/a.md`, 'x');
  put(`${projects}/p1/Memories/deep/b.md`, 'x');
  put(`${projects}/p1/memory-x/c.md`, 'x');
  symlinkSync(join(home, projects, 'p0', 'session-0.jsonl'), join(home, projects, 'p0', 'link.jsonl'));
  // 1 行が大きい記録。使用量の行は、その前後でも読める
  put(`${projects}/p2/big.jsonl`, [JSON.stringify({ type: 'user', message: { content: [{ type: 'image', data: 'A'.repeat(20 * 1024 * 1024) }] } }), claudeSession('big', 4), JSON.stringify({ x: '日本'.repeat(500_000) }), claudeSession('big', 4)].join('\n'));
  for (let index = 0; index < 6; index += 1) {
    const text = codexSession(`codex-${index}`, 40);
    const name = `2026/0${index}/rollout-${index}.jsonl`;
    put(`.codex/sessions/${name}`, text, random.int(9) * DAY_MS);
    if (index % 2 === 0) put(`.codex/archived_sessions/rollout-${index}.jsonl`, text, random.int(3) * DAY_MS);
  }
  for (const path of ['.codex/skills/a/SKILL.md', '.codex/skills/a/skill.md', '.codex/plugins/cache/x/y/SKILL.md', '.claude/skills/b/SKILL.md', '.codex/memories/m1.md', '.codex/memories/sub/m2.txt']) put(path, 'x');
  return { home, put, projects, claudeSession, repos };
}

const response = (id, more = {}) => ({
  provider: 'claude-code', response_id: id, session_id: 's', agent_id: null, family_id: 's', is_origin: 1, source_path: '/gone.jsonl', occurred_at: `${jstDay(1)}T01:00:00Z`, occurred_ms: NOON - DAY_MS, usage_date: jstDay(1), model: 'claude-opus-5', effort: 'high',
  repo_path: null, project_key: null, project_name: null, project_source: null, input_tokens: 10, cache_read_tokens: 20, cache_write_5m_tokens: 0, cache_write_1h_tokens: 5, cache_write_unknown_tokens: 1, output_tokens: 3, cost_usd: 99, cost_input_usd: 9, cost_cache_read_usd: 9,
  cost_cache_write_usd: 9, cost_output_usd: 9, cost_basis: 'old', codex_credits: 1, price_version: '2020-01-01', imported_at: '2026-01-01T00:00:00.000Z', ...more,
});

const seedFor = ({ home, projects, repos }) => (db) => {
  const insert = (table, row) => db.prepare(`INSERT INTO ${table} (${Object.keys(row).join(', ')}) VALUES (${Object.keys(row).map((name) => `@${name}`).join(', ')})`).run(row);
  // 前の版の値段で出した行・もう無い記録の行・前の読み方で読んだ記録
  for (const row of [
    response('old-1'), response('old-2', { provider: 'codex-cli', model: 'gpt-6-luna', usage_date: jstDay(3) }), response('old-3', { model: 'unknown-model', usage_date: jstDay(40) }), response('msg-old-1', { source_path: join(home, projects, 'p0/old.jsonl'), occurred_ms: NOON - 200 * DAY_MS, model: 'unknown', effort: 'unknown', is_origin: 0 }),
    ...Array.from({ length: 520 }, (_, index) => response(`many-${index}`, { family_id: `f${index}`, session_id: `f${index}`, usage_date: jstDay(index % 130), price_version: '2026-09-29', cost_usd: index % 5 === 0 ? null : index / 7, occurred_at: `${jstDay(index % 130)}T0${index % 10}:00:00Z`, project_name: index % 2 ? `P${index % 9}` : null, project_key: index % 2 ? `k${index % 9}` : null, project_source: index % 2 ? 'repository' : null })),
    response('odd-date', { usage_date: 'x', price_version: '2026-09-29' }),
  ]) insert('llm_usage_responses', row);
  const source = { provider: 'claude-code', session_id: null, modified_ms: 1, size_bytes: 1, imported_at: '2026-01-01T00:00:00.000Z', error: null, parser_version: 2 };
  insert('llm_usage_sources', { ...source, source_path: join(home, projects, 'p0/old.jsonl') });
  insert('llm_usage_sources', { ...source, source_path: join(home, projects, 'p0/session-0.jsonl') });
  insert('llm_usage_sources', { ...source, source_path: '/gone.jsonl' });
  insert('llm_usage_sources', { ...source, source_path: repos });
  insert('llm_usage_sources', { ...source, source_path: '/failed.jsonl', error: 'x', parser_version: 3 });
  insert('llm_usage_records', { source_path: '/gone.jsonl', session_id: 's', provider: 'claude-code', usage_date: '2026-01-02', model: 'm', effort: 'e', context_count: 1, input_tokens: 1, cached_input_tokens: 1, cache_write_5m_tokens: 1, cache_write_1h_tokens: 1, output_tokens: 1, total_tokens: 1, cost_usd: 1, cost_basis: 'b', imported_at: 'x' });
  const snapshot = { captured_at: '2026-01-01T00:00:00.000Z', skill_count: 3, memory_count: 4, genius_card_count: null, judgment_log_count: 5, source_errors_json: '[]' };
  ['x', '{}', JSON.stringify([null, 'x', [], { configuredModel: 5, available: 'yes', models: 'x' }, { configuredModel: 'm', available: true, models: [{ id: 'a', secret: 1 }, { id: 5 }, null, []] }]), '[]'].forEach((local, index) => {
    insert('llm_inventory_snapshots', { ...snapshot, snapshot_date: `2026-01-0${index + 1}`, skill_count: index * 2, genius_card_count: index > 1 ? index * 10 : null, local_llms_json: local });
  });
  db.prepare("INSERT INTO app_settings (key, value) VALUES ('llm.gamma.api_key', 'dummy-key'), ('llm.gamma.model', 'local-model')").run();
};

// 残量: 1 つの相手が、開始の時刻 (since) で答えを変える
const point = (more = {}) => ({ ts: Math.floor(NOW / 1000) - 100, provider: 'claude', plan: null, used5hPct: 1.5, usedWeeklyPct: null, reset5hAt: 5, resetWeeklyAt: null, secret: '写さない', ...more });
const REMAINING = {
  100: (res) => res.end(JSON.stringify({ points: [point(), point({ ts: 99 }), point({ ts: 100 }), point({ ts: 100 + 3600 }), point({ ts: 3701 }), point({ ts: 200.5, plan: 'max' })] })),
  101: (res) => res.writeHead(503).end('x'),
  102: (res) => res.end('null'),
  103: (res) => res.end('{"points":{}}'),
  104: (res) => res.end('<html>'),
  105: (res) => res.writeHead(302, { location: '/x' }).end(),
};
[{ ts: '5' }, { ts: 0 }, { ts: -1 }, { provider: 5 }, { plan: 5 }, { plan: undefined }, { used5hPct: '1' }, { resetWeeklyAt: undefined }].forEach((more, index) => { REMAINING[200 + index] = (res) => res.end(JSON.stringify({ points: [point(more)] })); });
REMAINING[300] = (res) => res.end(JSON.stringify({ points: [null] }));
REMAINING[301] = (res) => res.end(JSON.stringify({ points: Array(100_001).fill(point()) }));
REMAINING[302] = (res) => res.end(JSON.stringify({ points: Array(100_000).fill(point({ ts: 303 })) }));

async function startServices({ genius, models }) {
  const calls = new Map();
  const server = createServer((req, res) => {
    const url = new URL(req.url, 'http://x');
    if (url.pathname !== '/v1/cost/limit-timeseries' || Number(url.searchParams.get('since')) < 1000) calls.set(`${req.url} ${req.headers.authorization}`, (calls.get(`${req.url} ${req.headers.authorization}`) ?? 0) + 1);
    if (url.pathname === '/genius/api/clone/stats') return genius(res);
    if (url.pathname === '/local/models') return models(res);
    const since = Number(url.searchParams.get('since'));
    return (REMAINING[since] ?? ((other) => other.end(JSON.stringify({ points: [point({ ts: 100 }), point({ ts: Math.floor(NOW / 1000) - 60 })] }))))(res);
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return {
    base: `http://127.0.0.1:${server.address().port}`,
    check: () => [...calls].filter(([, count]) => count % 2 !== 0).map(([key, count]) => `${key} が ${count} 回`),
    stop: () => { server.closeAllConnections(); server.close(); },
  };
}

const json = (body) => (res) => res.end(typeof body === 'string' ? body : JSON.stringify(body));
const fail = (status) => (res) => res.writeHead(status, status < 400 ? { location: '/x' } : {}).end('{}');

const get = (path, more = {}) => ({ path: `/api/llm-usage${path}`, ...more });
const startSync = { method: 'POST', path: '/api/llm-usage/sync' };
export const finished = { path: '/api/llm-usage/sync', until: (status) => status.state !== 'running', patience: 90_000 };
const span = (query) => get(`/remaining${query}`);
// 今の時刻から数える区間。両方の本体が見る秒が割れることがあるので、時刻だけを伏せる
const floating = { rewrite: (body) => body.replace(/"(from|to|now)":\d+/g, '"$1":0') };
const PERIODS = ['', `?from=${jstDay(120)}`, `?from=${jstDay(5)}&to=${jstDay(2)}`, `?to=${jstDay(3)}`, `?from=${jstDay(1)}&to=${jstDay(2)}`, '?from=', '?from=2026-02-30', '?to=x', '?from=0999-01-01', '?from=1000-01-01&to=1000-01-02', '?from=2024-02-29&to=2024-03-01', '?from=2026-1-2', '?from=0000-01-01', '?to=2026-12-31x'];

export async function setupWith({ genius = json({ total: 12 }), models = json({ data: [{ id: 'a' }, { id: 5 }, { id: 'b', more: 1 }] }), env = {}, requests, seeded = true }) {
  const made = makeHome();
  const services = await startServices({ genius, models });
  const seedDb = seedFor(made);
  return {
    requests: requests(made),
    seed: (db) => {
      if (seeded) seedDb(db);
      db.prepare("INSERT INTO app_settings (key, value) VALUES ('llm.gamma.base_url', ?)").run(`${services.base}/local//`);
    },
    env: { HOME: made.home, GENIUS_URL: `${services.base}/genius/`, CONCORDIA_URL: `${services.base}/ignored?x=1#y`, ...env },
    check: services.check,
    stop: async () => { services.stop(); rmSync(made.home, { recursive: true, force: true }); },
  };
}

// 書き足されたファイル・消えたファイル・写されたファイルのあとで、もう一度読む
const afterChange = (change) => ({ ...finished, until: (() => { let changed = false; return () => { if (!changed) { changed = true; change(); } return true; }; })() });

export const setup = () => setupWith({
  requests: ({ home, projects, claudeSession, put }) => [
    get('/sync'), ...PERIODS.map((query) => get(query)), startSync, finished, ...PERIODS.map((query) => get(query)),
    startSync, finished, get(''),
    afterChange(() => {
      appendFileSync(join(home, projects, 'p0/session-0.jsonl'), `\n${claudeSession('session-0', 6)}`);
      copyFileSync(join(home, projects, 'p1/session-1.jsonl'), join(home, projects, 'p2/copied.jsonl'));
      rmSync(join(home, projects, 'p2/session-2.jsonl'));
      put(`${projects}/p2/late.jsonl`, claudeSession('late', 10), 0);
    }),
    startSync, finished, get(`?from=${jstDay(12)}`),
    ...['?range=1h&from=100', ...Object.keys(REMAINING).map((since) => `?range=3m&from=${since}`)].map((query) => span(query)), span('?range=1d&from=00100'),
    ...['?range=', '?range=2w', '?range=toString', '?from=', '?from=-1', '?from=1.5', '?from=x', '?from=99999999999999999999', '?from=99999999999', '?range=1h&from=1e3'].map((query) => span(query)),
    span('?from=0'), { ...span(''), ...floating }, { ...span('?range=1d'), ...floating },
    { ...get(''), headers: { origin: 'https://evil.test' } }, { ...startSync, headers: { host: 'evil.test' } }, { ...span(''), headers: { origin: 'https://evil.test' } }, { method: 'DELETE', path: '/api/llm-usage/sync' }, get('/x'),
  ],
});

const once_ = [startSync, finished, get('')];
const variant = (name, options) => ({ name, setup: () => setupWith({ requests: () => once_, seeded: false, ...options }) });
export const variants = [
  variant('codex-home', { env: { CODEX_HOME: '/nowhere/codex', MEMORIA_LLM_IMPORT_DAYS: '2.9' } }),
  variant('days-empty', { env: { MEMORIA_LLM_IMPORT_DAYS: '' } }), variant('days-odd', { env: { MEMORIA_LLM_IMPORT_DAYS: 'x' } }), variant('days-many', { env: { MEMORIA_LLM_IMPORT_DAYS: '400' } }),
  variant('sources-fail', { genius: fail(500), models: fail(404) }), variant('sources-odd', { genius: json({ total: '5' }), models: json({ data: 'x' }) }), variant('sources-null', { genius: json('null'), models: json({}) }),
  variant('sources-broken', { genius: json('x'), models: json({ data: [null] }) }), variant('sources-none', { genius: undefined, env: { GENIUS_URL: '' }, models: json({ data: [] }) }),
  ...Object.entries({ unset: { CONCORDIA_URL: undefined }, empty: { CONCORDIA_URL: '', MEMORIA_CONCORDIA_URL: 'http://127.0.0.1:9' }, odd: { CONCORDIA_URL: 'x' }, ftp: { CONCORDIA_URL: 'ftp://127.0.0.1' }, secret: { CONCORDIA_URL: 'http://a:b@127.0.0.1:9' }, unreachable: { CONCORDIA_URL: undefined, MEMORIA_CONCORDIA_URL: 'http://127.0.0.1:9' } })
    .map(([name, env]) => variant(`concordia-${name}`, { env, requests: () => [span('?from=5')] })),
];
