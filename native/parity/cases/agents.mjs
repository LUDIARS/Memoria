// 作業を AI に任せる口。CLI は偽物 (fixtures/bin/fake-agent.mjs)、Concordia と Actio も偽物を立てる
import { once } from 'node:events';
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { hostname, tmpdir } from 'node:os';
import { join } from 'node:path';
import { text } from 'node:stream/consumers';
import { fileURLToPath } from 'node:url';

import { actioTask, callDifferences, startActioPair } from '../lib/fake-actio.mjs';
import { saveSettings } from '../lib/fake-llm-api.mjs';

const FAKE_AGENT = fileURLToPath(new URL('../fixtures/bin/fake-agent.mjs', import.meta.url));
const MODULE = fileURLToPath(new URL('../fixtures/concordia-module.mjs', import.meta.url));
const AGENT_TOKEN = 'agent-parity-token';

const WORK = {
  ok: { title: '作業 😀', details: '詳しい説明', deadline: '2026-01-05' }, fails: { exit: 3, stderr: '警告\n', lines: ['一', '', '  ', '二 😀', '三', '四', '五', '六', '七'] }, killed: { kill: 'SIGTERM' },
  long: { lines: [`${'長い行 😀'.repeat(300)}`, 'x'.repeat(590), '終わり'] }, silent: { silent: true, exit: 1 }, slow: { silent: true, sleepMs: 60_000 }, big: { silent: true, lines: Array.from({ length: 3000 }, (_, i) => `行 ${i}`) },
};
const TASKS = Object.entries(WORK).map(([id, order]) => actioTask(id, order.title ? order : { description: `AGENT${JSON.stringify(order)}`, title: id }));
const taskId = (id) => Object.keys(WORK).indexOf(id) + 1;

const rows = (dir) => [[1, 'プロジェクト', dir, ' 規則 \n', 'claude_code'], [2, 'codex の', dir, null, 'codex'], [3, 'gemini の', dir, '', 'gemini'], [4, '相対', 'relative/dir', null, 'claude_code'], [5, '無い所', '/nonexistent/project', null, 'claude_code'], [6, '知らない相手', dir, null, 'x']];

/** 毎回変わる名前と番号。 */
const steady = (body) => body.replace(/run_\d+_[0-9a-z]+\.log/g, '<log>').replace(/"pid":\d+/g, '"pid":0');
// 人が止めたものは、C++ 版では failed でなく cancelled で終わり、記録の文も「中止」になる
const asStopped = (text) => text.replaceAll('[AI実装失敗] slow', '[AI実装中止] slow');
const asCancelled = (run) => (run.id === 8 ? { ...run, status: 'cancelled' } : run);
export const fixRow = (table, row) => {
  if (table === 'agent_runs') return asCancelled({ ...row, log_path: '<log>', pid: row.pid === null ? null : 0 });
  return typeof row.content === 'string' ? { ...row, content: asStopped(row.content) } : row;
};

const get = (path, more) => ({ path, rewrite: steady, ...more });
const start = (task, body, more) => ({ method: 'POST', path: `/api/tasks/${typeof task === 'string' ? taskId(task) : task}/agent-run`, body, rewrite: steady, ...more });
const cancelled = { intended: (json) => ({ ...json, run: asCancelled(json.run) }) };
const finished = (id, more) => get(`/api/agent-runs/${id}`, { until: (body) => body.running === false, ...more });
// Node 版は、行を書き終えたあとも、ログのファイルをまだ書き出していることがある
const ENDINGS = ['----- finished -----', "を残します。", 'error] '];
const log = (id, query = '', more = {}) => get(`/api/agent-runs/${id}/log${query}`, query ? more : { ...more, until: ({ log }) => log === undefined || log.endsWith('\n') && ENDINGS.some((ending) => log.includes(ending)) });
const cancel = (id) => ({ method: 'POST', path: `/api/agent-runs/${id}/cancel` });
const project = (method, id, body) => ({ method, path: `/api/agent-projects${id ? `/${id}` : ''}`, body });

const projects = [
  get('/api/agent-projects'), project('POST', 0, { name: ' 新しい ', path: ' /tmp ', rules: 'r', default_agent: 'codex' }), project('POST', 0, { name: 5, path: 6, rules: 7, default_agent: 'x' }), project('POST', 0, { name: 'x' }), project('POST', 0, { path: 'x' }), project('POST', 0, '{'),
  project('PATCH', 7, { name: ' 直した ', path: ' p ', rules: null, default_agent: 'gemini' }), project('PATCH', 7, { rules: 5, default_agent: 'x', name: null }), project('PATCH', 7, {}), project('PATCH', 99, {}), project('PATCH', 'x', {}), project('DELETE', 8), project('DELETE', 8), get('/api/agent-projects'),
];
const refused = [
  start(99, { project_id: 1 }), start('ok', {}), start('ok', { project_id: 0 }), start('ok', { project_id: 'x' }), start('ok', { project_id: 99 }), start('ok', { project_id: 4 }), start('ok', { project_id: 5 }), start('ok', { project_id: 6 }), start('ok', '{'),
  start('ok', { project_id: 1, model: 'gpt-5' }, { note: 'Claude に Codex のモデル' }), start('ok', { project_id: 2, model: 'claude-x' }), start('ok', { project_id: 1, model: 'a b' }),
];
const headers = (host, more) => ({ headers: { host, ...more } });
const guarded = [
  get('/api/agent-projects', headers('evil.example')), get('/api/agent-projects', headers(hostname())), get('/api/agent-projects', headers(hostname(), { 'x-memoria-agent-token': 'x' })), get('/api/agent-projects', headers(hostname(), { 'x-memoria-agent-token': AGENT_TOKEN })),
  get('/api/agent-runs', headers('localhost:1', { origin: 'https://evil.example' })), start('ok', { project_id: 1 }, headers(hostname())),
];
const runs = [
  start('ok', { project_id: 1 }), finished(1), log(1), ...[35, 700, 701, 702].map((tail) => log(1, `?tail=${tail}`)), log(1, '?tail=0'), log(1, '?tail=-1'), log(1, '?tail=x'), log(1, '?tail=35.5'), cancel(1),
  start('fails', { project_id: '2', agent: 'x', model: '  ' }), finished(2), log(2), start('killed', { project_id: 1, agent: 'codex', model: 'codex-mini-latest' }), finished(3), log(3), start('long', { project_id: 1, model: ' opus ' }), finished(4),
  start('ok', { project_id: 3 }), finished(5), log(5), start('silent', { project_id: 1, model: 'claude-custom-1' }), finished(6), log(6), start('big', { project_id: 1 }), finished(7), log(7, '?tail=35'),
  start('slow', { project_id: 1 }), get('/api/agent-runs/8', { until: (body) => body.running }), cancel(8), finished(8, cancelled), log(8, '', cancelled), cancel(99), cancel('x'), get('/api/agent-runs/99'), log(99), get('/api/agent-runs/-1/log'),
  ...['', '?limit=1', '?limit=0', '?limit=x', '?task_id=1', '?task_id=x', '?project_id=1&limit=2', '?task_id=1&project_id=3', '?task_id='].map((query) => get(`/api/agent-runs${query}`, { rewrite: (body) => sameSecond(steady(body)), intended: (json) => ({ ...json, items: json.items.map(asCancelled) }) })),
  { path: '/api/activity/events?limit=50', rewrite: (body) => asStopped(steady(body)) },
];
/** 始めた秒が同じ行の並びは決まらないので、番号の順に直して比べる。 */
function sameSecond(body) { const parsed = JSON.parse(body); parsed.items.sort((a, b) => a.id - b.id); return JSON.stringify(parsed); }

function suite({ requests, settings = {}, env = {}, seedMore = () => {} }) {
  return async () => {
    const dir = mkdtempSync(join(tmpdir(), 'memoria-parity-agents-'));
    const actio = await startActioPair({ tasks: TASKS });
    return {
      requests, envs: actio.envs, check: actio.check,
      env: { MEMORIA_AGENT_TOKEN: AGENT_TOKEN, ANTHROPIC_API_KEY: 'dummy', OPENAI_API_KEY: 'dummy', LICTOR_SESSION: 'x', PARITY_MARK: 'seen', LUDIARS_ONESHOT_MODEL_SOL: 'gpt-parity-sol', ...env },
      seed(db) {
        const insert = db.prepare('INSERT INTO agent_projects (id, name, path, rules, default_agent) VALUES (?, ?, ?, ?, ?)');
        for (const row of rows(dir)) insert.run(...row);
        const ids = db.prepare('INSERT INTO actio_task_ids (id, actio_id) VALUES (?, ?)');
        TASKS.forEach((task, index) => ids.run(index + 1, task.id));
        // 始めた秒が同じ行の並びは決まらないので、件数を絞る要求には、いつも先頭に来る行を返させる
        db.exec("INSERT INTO agent_runs (id, task_id, project_id, agent, started_at, status) VALUES (-1, 1, 1, 'codex', '2999-01-01 00:00:00', 'done'), (-2, NULL, 1, 'gemini', '2999-01-02 00:00:00', 'done')");
        saveSettings(db, { 'llm.bin.claude': FAKE_AGENT, 'llm.bin.codex': FAKE_AGENT, 'llm.bin.gemini': FAKE_AGENT, ...settings });
        seedMore(db);
      },
      stop: async () => { await actio.stop(); rmSync(dir, { recursive: true, force: true }); },
    };
  };
}

export const setup = suite({ requests: [...projects, ...refused, ...guarded, ...runs], settings: { 'runtime.git_bash_path': 'C:/bash.exe' } });

/** 偽の Concordia。scene ごとに 1 つの失敗を起こす。 */
async function startConcordia(scene, tokenFile) {
  const calls = [];
  let polls = 0;
  const server = createServer(async (req, res) => {
    const body = await text(req);
    calls.push({ method: req.method, path: req.url, authorization: req.headers.authorization, body });
    const answer = (status, value) => res.writeHead(status, { 'content-type': 'application/json' }).end(typeof value === 'string' ? value : JSON.stringify(value));
    if (req.url === '/v1/spawn/info') return answer(200, scene === 'no-token-path' ? {} : { token_path: scene === 'no-token-file' ? '/nonexistent/token' : tokenFile, platform_supported: true });
    if (req.url === '/v1/spawn') return scene === 'refused' ? answer(400, { ok: false, error: 'cwd が無い' }) : scene === 'odd-refusal' ? answer(200, { ok: 1 }) : answer(200, { ok: true, id: scene === 'no-id' ? 5 : 'spawn-1', pid: scene === 'no-pid' ? 'x' : 4321, command: [] });
    if (req.url.startsWith('/v1/sessions?')) {
      polls += 1;
      if (polls === 1) return answer(200, scene === 'odd-list' ? '<html>' : { sessions: [] });
      const now = Math.floor(Date.now() / 1000);
      const { cwd } = JSON.parse(calls.find((call) => call.path === '/v1/spawn').body);
      return answer(200, { sessions: [{ id: 'old', repo_path: cwd, started_at: now - 100 }, { id: 'elsewhere', repo_path: `${cwd}/x`, started_at: now }, { id: 'odd', repo_path: cwd, started_at: 'x' }, { id: 'lictor-1/2', repo_path: `${cwd.toUpperCase().replaceAll('/', '\\')}//`, started_at: now }] });
    }
    return scene === 'inject-fails' ? answer(500, 'x') : answer(200, { ok: true });
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return { calls, base: `http://127.0.0.1:${server.address().port}`, stop: () => new Promise((resolve) => { server.close(resolve); server.closeAllConnections(); }) };
}

// 部品の置き場所の代わりに、Concordia の番地を残す。読み込みの方法が違うだけなので、その 2 行だけをそろえてから比べる
const sameModule = (body) => steady(body).replace(/# concordia(?: module)?: [^\\]*/, '# concordia: <where>').replace(/spawn \((?:module=)?[^)]*\)/, 'spawn (<where>)');
const settled = (id) => get(`/api/agent-runs/${id}`, { until: (body) => body.run.finished_at !== null || body.run.status === 'running' });
const inConcordia = (scene, body) => ({
  name: `concordia-${scene}`,
  setup: async () => {
    const dir = mkdtempSync(join(tmpdir(), 'memoria-parity-concordia-'));
    const tokenFile = join(dir, 'token');
    writeFileSync(tokenFile, scene === 'empty-token' ? ' \n' : ' secret-token \n');
    const pair = [await startConcordia(scene, tokenFile), await startConcordia(scene, tokenFile)];
    const inner = await suite({ requests: [start('ok', body), settled(1), { ...log(1), rewrite: sameModule }, cancel(1), get('/api/agent-runs')], settings: { 'llm.task_runner': ' Concordia ', 'llm.concordia.module_path': MODULE } })();
    return {
      ...inner, envs: inner.envs.map((env, side) => ({ ...env, MEMORIA_CONCORDIA_URL: `${pair[side].base}/` })),
      check: () => [...inner.check(), ...callDifferences(...pair.map(({ calls }) => calls))],
      stop: async () => { await inner.stop(); await Promise.all(pair.map((concordia) => concordia.stop())); rmSync(dir, { recursive: true, force: true }); },
    };
  },
});

// すぐに失敗すると、Node 版の要約は、ログを書き出し終える前に読むので決まらない
const noSummary = (body) => steady(body).replace(/"summary":"(?:[^"\\]|\\.)*"/, '"summary":"<summary>"');

export const variants = [
  { name: 'missing-cli', setup: suite({ settings: { 'llm.bin.claude': '/nonexistent/claude', 'llm.bin.codex': 'no-such-codex', 'llm.bin.gemini': tmpdir() }, requests: [1, 2, 3].flatMap((id) => [start('ok', { project_id: id }), { ...finished(id), rewrite: noSummary }, { ...log(id), rewrite: noSummary }]) }), fixRow: (table, row) => (table === 'agent_runs' ? { ...fixRow(table, row), summary: null } : row) },
  { name: 'odd-runner', setup: suite({ settings: { 'llm.task_runner': ' Other ' }, requests: [start('ok', { project_id: 1 }), get('/api/agent-runs')] }) },
  { name: 'blank-runner', setup: suite({ settings: { 'llm.task_runner': ' ' }, requests: [start('ok', { project_id: 1 }), finished(1)] }) },
  { name: 'unresolved-role', setup: suite({ env: { LUDIARS_ONESHOT_MODEL_SOL: '', XDG_STATE_HOME: '/nonexistent' }, requests: [start('ok', { project_id: 2 }), get('/api/agent-runs')] }) },
  inConcordia('ok', { project_id: 1, model: 'any model' }), inConcordia('no-pid', { project_id: 2 }), ...['no-token-path', 'empty-token', 'refused', 'odd-refusal', 'no-id', 'odd-list', 'inject-fails'].map((scene) => inConcordia(scene, { project_id: 3 })),
];
