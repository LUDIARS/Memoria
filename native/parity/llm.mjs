// LLM の呼び出しと待ち行列を、偽の CLI と偽の API を相手に Node 版と C++ 版で動かし、相手に届いたものと結果を比べる。
//   node native/parity/llm.mjs --probe <memoria-parity-probe> [--server <server ディレクトリ>] [-v] [組の名前 ...]
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { once } from 'node:events';
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, symlinkSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { text } from 'node:stream/consumers';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual, parseArgs } from 'node:util';

import { dumpRows } from './lib/compare.mjs';
import { openWith } from './lib/db-shape.mjs';
import { startFakeApi } from './lib/fake-llm-api.mjs';
import { startOutside } from './lib/outside.mjs';
import { groups } from './llm-cases.mjs';
import { writeAdapters } from './packet-samples.mjs';

const here = dirname(fileURLToPath(import.meta.url));
const { values: args, positionals } = parseArgs({ allowPositionals: true, options: { probe: { type: 'string' }, server: { type: 'string' }, verbose: { type: 'boolean', short: 'v' } } });
assert(args.probe, '--probe <memoria-parity-probe> が要ります');
const serverDir = resolve(args.server ?? join(here, '..', '..', 'server'));

// わざと変えた所。Node 版の答えを、この形に直してから比べる
const intended = {
  books: (answer) => answer.replace(/"978[\dX]*NaN"/g, 'null'), // 途中に X のあるものは ISBN ではない
  photos: (meta) => (Math.abs(meta.lat) > 90 || Math.abs(meta.lon) > 180 ? { ...meta, lat: null, lon: null } : meta), // 地球に無い場所
};

function readRows(dataDir) {
  const db = openWith(serverDir)(join(dataDir, 'memoria.db'), { readonly: true });
  try { return dumpRows(db); } finally { db.close(); }
}

async function runSide(work, side, group) {
  const dir = join(work, side);
  const bin = join(dir, 'bin');
  mkdirSync(bin, { recursive: true });
  for (const cli of ['claude', 'codex', 'gemini']) symlinkSync(join(here, 'fixtures', 'bin', 'fake-llm.mjs'), join(bin, cli));
  const api = await startFakeApi();
  const fill = (value) => JSON.parse(JSON.stringify(value).replaceAll('<api>', api.base).replaceAll('<work>', work));
  const photos = group.photos?.map((bytes, index) => {
    const path = join(dir, `photo-${index}`);
    writeFileSync(path, bytes);
    return path;
  });
  const packets = group.packets?.map(({ adapters, ...sample }, index) => ({ ...sample, dir: writeAdapters(join(dir, `packets-${index}`), adapters) }));
  const command = side === 'node'
    ? [process.execPath, ['--import', 'tsx', join(here, 'lib', 'node-probe.mjs')]]
    : [resolve(args.probe), []];
  try {
    const env = { PATH: `${bin}:${dirname(process.execPath)}:/usr/bin:/bin`, HOME: work, TMPDIR: work, ...fill(group.env ?? {}) };
    const child = spawn(command[0], command[1], { cwd: serverDir, env, stdio: ['pipe', 'pipe', 'inherit'] });
    child.stdin.end(JSON.stringify(fill({ openaiBaseUrl: '<api>/ok/v1', ...group.openaiBaseUrl && { openaiBaseUrl: group.openaiBaseUrl }, runs: group.runs, queue: group.queue,
      texts: group.texts, photos, shops: group.shops, forms: group.forms, checks: group.checks, patterns: group.patterns, pages: group.savedPages, rails: group.rails, walks: group.walks, books: group.books, packets, background: group.background && { ...group.background, dataDir: join(dir, 'data') } })));
    const [output] = await Promise.all([text(child.stdout), once(child, 'exit')]);
    assert.equal(child.exitCode, 0, `${side} の道具が失敗しました`);
    const log = join(dir, 'calls.jsonl');
    const mask = (value) => value.replaceAll(api.base, '<api>').replaceAll(dir, '<side>').replace(/memoria-summary-\w+/g, '<private>');
    const cli = existsSync(log) ? mask(readFileSync(log, 'utf8')).trim().split('\n').map((line) => JSON.parse(line)) : [];
    return { ...JSON.parse(mask(output)), cli, api: JSON.parse(mask(JSON.stringify(api.calls))), rows: group.background && JSON.parse(mask(JSON.stringify(readRows(join(dir, 'data'))))) };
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

const byBody = (calls) => calls.sort((a, b) => (a.body < b.body ? -1 : 1));
/** 決まった順に 1 つずつ動かすので、届いた順に比べられる。並んで飛ぶもの (Concordia への転送と、別々の待ち行列の仕事) は、中身の順に揃える。 */
const splitForwards = (calls, isParallel) => {
  const api = calls.filter((call) => call.path !== '/v1/chat');
  return { api: isParallel ? byBody(api) : api, forwards: byBody(calls.filter((call) => call.path === '/v1/chat')) };
};

let failures = 0;
for (const entry of groups.filter(({ name }) => positionals.length === 0 || positionals.includes(name))) {
  const outside = entry.pages ? await startOutside(entry.pages, { headers: ['host', 'user-agent', 'accept', 'accept-language'] }) : null;
  if (entry.pages && !outside) {
    console.log(`note ${entry.name}: 偽の Web サーバの番地がこの端末に無いので比べていない (lib/outside.mjs)`);
    continue;
  }
  const group = outside ? { ...entry, background: entry.background(outside.base) } : entry;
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
    const [nodeCalls, cppCalls] = [node, cpp].map((side) => splitForwards(side.api, Boolean(group.background)));
    found += compare(`${group.name}: API に届いたもの`, nodeCalls.api, cppCalls.api);
    found += compare(`${group.name}: Concordia に届いたもの`, nodeCalls.forwards, cppCalls.forwards);
    if (group.queue) found += compare(`${group.name}: 待ち行列`, node.queue.map(maskTimes), cpp.queue.map(maskTimes));
    (group.texts ?? []).forEach((html, index) => { found += compare(`${group.name}: ${JSON.stringify(html).slice(0, 2000)}`, node.texts[index], cpp.texts[index]); });
    for (const key of ['shops', 'forms', 'checks', 'patterns', 'pages', 'rails', 'walks', 'books', 'packets']) (node[key] ?? []).forEach((_, index) => { found += compare(`${group.name}: ${JSON.stringify((group[key] ?? group.savedPages)[index] ?? '全体のまとめ').slice(0, 2000)}`, intended[key]?.(JSON.stringify(node[key][index])) ?? JSON.stringify(node[key][index]), JSON.stringify(cpp[key][index])); });
    (group.photos ?? []).forEach((bytes, index) => { found += compare(`${group.name}: ${index} 番の写真 ${bytes.toString('base64').slice(0, 2000)}`, intended.photos(node.photos[index]), cpp.photos[index]); });
    if (group.background) found += compare(`${group.name}: 終わった仕事`, JSON.stringify(node.background), JSON.stringify(cpp.background));
    for (const table of Object.keys({ ...node.rows, ...cpp.rows })) {
      const fix = (rows) => rows?.map((row) => group.background.fixRow?.(table, row) ?? row);
      found += compare(`${group.name}: DB の行 ${table}`, fix(node.rows[table]), fix(cpp.rows[table]));
    }
    for (const problem of outside?.check() ?? []) found += compare(`${group.name}: 外への要求`, '2 回ずつ', problem);
    console.log(`${found === 0 ? 'ok  ' : 'FAIL'} ${group.name}: 仕事 ${(group.background?.jobs ?? group.runs).length} 個、${group.texts ? `HTML ${group.texts.length} 個、` : ''}${group.photos ? `写真 ${group.photos.length} 枚、` : ''}${group.shops ? `店のページ ${group.shops.length} 個、` : ''}${group.forms ? `文字の並び ${group.forms.length} 個、` : ''}${group.savedPages ? `保存したページ ${group.savedPages.length} 個、` : ''}${group.rails ? `運行情報のページ ${group.rails.length} 個、` : ''}${group.walks ? `歩いた跡 ${group.walks.length} 本、` : ''}${group.patterns ? `正規表現 ${group.patterns.length} 個、` : ''}${group.checks ? `検査する文 ${group.checks.length} 個、` : ''}${group.books ? `本の文 ${group.books.length} 個、` : ''}${group.packets ? `通信の記録 ${group.packets.length} 組、` : ''}CLI ${cpp.cli.length} 回、API ${cpp.api.length} 回、違い ${found} 個`);
  } finally {
    rmSync(work, { recursive: true, force: true });
    await outside?.stop();
  }
  failures += found;
}
process.exitCode = failures === 0 ? 0 : 1;
