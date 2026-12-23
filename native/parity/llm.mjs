// LLM の呼び出しと待ち行列を、偽の CLI と偽の API を相手に Node 版と C++ 版で動かし、相手に届いたものと結果を比べる。
//   node native/parity/llm.mjs --probe <memoria-parity-probe> [--server <server ディレクトリ>] [-v]
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { once } from 'node:events';
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, symlinkSync, writeFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { text } from 'node:stream/consumers';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual, parseArgs } from 'node:util';

import { groups } from './llm-cases.mjs';

const here = dirname(fileURLToPath(import.meta.url));
const { values: args } = parseArgs({ options: { probe: { type: 'string' }, server: { type: 'string' }, verbose: { type: 'boolean', short: 'v' } } });
assert(args.probe, '--probe <memoria-parity-probe> が要ります');
const serverDir = resolve(args.server ?? join(here, '..', '..', 'server'));

/** パスの頭で振る舞いを選べる、偽の OpenAI 互換サーバと Concordia。 */
async function startFakeApi() {
  const calls = [];
  const reply = (content) => JSON.stringify({ choices: [{ message: { role: 'assistant', content } }] });
  const scenes = {
    ok: () => [200, reply('APIの返事')],
    empty: () => [200, '{"choices":[]}'],
    'null-content': () => [200, reply(null)],
    bom: () => [200, `\ufeff${reply('頭に印のある返事')}`],
    fails: () => [500, `${'失敗'.repeat(300)}`],
    tools: () => [200, '{"choices":[{"message":{"content":"x","tool_calls":[{"name":"shell"}]}}]}'],
    blank: () => [200, reply(' \n ')],
    huge: () => [200, reply('x'.repeat(1024 * 1024 + 1))],
  };
  const server = createServer(async (req, res) => {
    const body = await text(req);
    const headers = Object.fromEntries(['content-type', 'authorization'].map((name) => [name, req.headers[name]]));
    calls.push({ method: req.method, path: req.url, headers, body: body.replace(/duration=\d+ms/g, 'duration=<ms>') });
    if (req.url.startsWith('/hangs/')) return;
    const [status, answer] = (scenes[req.url.split('/')[1]] ?? scenes.ok)();
    res.writeHead(status, { 'content-type': 'application/json' }).end(answer);
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return { calls, base: `http://127.0.0.1:${server.address().port}`, close: () => { server.closeAllConnections(); server.close(); } };
}

async function runSide(work, side, group) {
  const dir = join(work, side);
  const bin = join(dir, 'bin');
  mkdirSync(bin, { recursive: true });
  for (const cli of ['claude', 'codex', 'gemini']) symlinkSync(join(here, 'fixtures', 'bin', 'fake-llm.mjs'), join(bin, cli));
  const api = await startFakeApi();
  const fill = (value) => JSON.parse(JSON.stringify(value).replaceAll('<api>', api.base).replaceAll('<work>', work));
  const command = side === 'node'
    ? [process.execPath, ['--import', 'tsx', join(here, 'lib', 'node-probe.mjs')]]
    : [resolve(args.probe), []];
  try {
    const env = { PATH: `${bin}:${dirname(process.execPath)}:/usr/bin:/bin`, HOME: work, TMPDIR: work, ...fill(group.env ?? {}) };
    const child = spawn(command[0], command[1], { cwd: serverDir, env, stdio: ['pipe', 'pipe', 'inherit'] });
    child.stdin.end(JSON.stringify(fill({ openaiBaseUrl: '<api>/ok/v1', ...group.openaiBaseUrl && { openaiBaseUrl: group.openaiBaseUrl }, runs: group.runs, queue: group.queue })));
    const [output] = await Promise.all([text(child.stdout), once(child, 'exit')]);
    assert.equal(child.exitCode, 0, `${side} の道具が失敗しました`);
    const log = join(dir, 'calls.jsonl');
    const mask = (value) => value.replaceAll(api.base, '<api>').replaceAll(dir, '<side>').replace(/memoria-summary-\w+/g, '<private>');
    const cli = existsSync(log) ? mask(readFileSync(log, 'utf8')).trim().split('\n').map((line) => JSON.parse(line)) : [];
    return { ...JSON.parse(mask(output)), cli, api: JSON.parse(mask(JSON.stringify(api.calls))) };
  } finally { api.close(); }
}

const TIMES = ['enqueuedAt', 'startedAt', 'finishedAt'];
function maskTimes(snapshot) {
  for (const item of [...snapshot.items, ...snapshot.history]) for (const key of TIMES) if (typeof item[key] === 'number') item[key] = '<time>';
  return JSON.stringify(snapshot);	// キーの順も比べる
}

function compare(title, expected, actual) {
  if (isDeepStrictEqual(expected, actual)) {
    if (args.verbose) console.log(`ok   ${title}: ${JSON.stringify(actual).slice(0, 300)}`);
    return 0;
  }
  console.log(`FAIL ${title}\n--- Node\n${JSON.stringify(expected, null, 1)?.slice(0, 3000)}\n--- C++\n${JSON.stringify(actual, null, 1)?.slice(0, 3000)}`);
  return 1;
}

/** 決まった順に 1 つずつ動かすので、届いた順に比べられる。Concordia への転送だけは並んで飛ぶので、中身の順に揃える。 */
const splitForwards = (calls) => ({
  api: calls.filter((call) => call.path !== '/v1/chat'),
  forwards: calls.filter((call) => call.path === '/v1/chat').sort((a, b) => (a.body < b.body ? -1 : 1)),
});

let failures = 0;
for (const group of groups) {
  const work = mkdtempSync(join(tmpdir(), 'memoria-llm-parity-'));
  let found = 0;
  try {
    writeFileSync(join(work, 'roles.json'), JSON.stringify({ schemaVersion: 1, roles: {
      claude: { opus: 'claude-opus-fixture', sonnet: 'claude-sonnet-fixture', haiku: 'claude-haiku-fixture[200k]' },
      codex: { sol: 'gpt-fixture-sol', luna: 'gpt-fixture-luna' },
    } }));
    const [node, cpp] = await Promise.all(['node', 'cpp'].map((side) => runSide(work, side, group)));
    group.runs.forEach((run, index) => {
      const expected = run.intended ? run.intended(node.runs[index]) : node.runs[index];
      found += compare(`${group.name}: ${run.note ?? run.task} の結果`, expected, cpp.runs[index]);
    });
    found += compare(`${group.name}: CLI に届いたもの`, node.cli, cpp.cli);
    const [nodeCalls, cppCalls] = [splitForwards(node.api), splitForwards(cpp.api)];
    found += compare(`${group.name}: API に届いたもの`, nodeCalls.api, cppCalls.api);
    found += compare(`${group.name}: Concordia に届いたもの`, nodeCalls.forwards, cppCalls.forwards);
    if (group.queue) found += compare(`${group.name}: 待ち行列`, node.queue.map(maskTimes), cpp.queue.map(maskTimes));
    console.log(`${found === 0 ? 'ok  ' : 'FAIL'} ${group.name}: 仕事 ${group.runs.length} 個、CLI ${cpp.cli.length} 回、API ${cpp.api.length} 回、違い ${found} 個`);
  } finally { rmSync(work, { recursive: true, force: true }); }
  failures += found;
}
process.exitCode = failures === 0 ? 0 : 1;
