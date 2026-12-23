// 同じ data から起動した Node 版と C++ 版へ同じ要求を順に送り、応答と、最後の DB の中身を比べる。
//   node native/parity/http.mjs --native <memoria-server> [--server <server ディレクトリ>] [領域 ...]
// 要求は cases/<領域>.mjs に書く。export するもの:
//   requests: 送る要求の並び ({ method, path, headers, body, note })
//     intended(json): わざと変えた所。Node 版の応答をこの関数で直してから比べる
//     mask: 毎回変わる値の、本文の JSON のキー (いちばん外側だけ)。両方にあることだけを確かめる
//   seed(db): 始める前の DB に入れる行 (省ける)
//   env: 両方のサーバに渡す環境変数 (省ける)
//   variants: 別の始め方で動かす組 [{ name, seed, requests }] (省ける)
import assert from 'node:assert/strict';
import { cpSync, mkdirSync, mkdtempSync, readdirSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual, parseArgs } from 'node:util';
import { execFileSync } from 'node:child_process';

import { dumpRows, maskNow, send } from './lib/compare.mjs';
import { openWith } from './lib/db-shape.mjs';
import { startNativeServer, startNodeServer } from './lib/servers.mjs';

const here = dirname(fileURLToPath(import.meta.url));
const { values: args, positionals } = parseArgs({
  allowPositionals: true,
  options: { native: { type: 'string' }, server: { type: 'string' }, verbose: { type: 'boolean', short: 'v' } },
});
assert(args.native, '--native <memoria-server> が要ります');
const native = resolve(args.native);
const serverDir = resolve(args.server ?? join(here, '..', '..', 'server'));
const open = openWith(serverDir);
const names = positionals.length > 0 ? positionals : readdirSync(join(here, 'cases')).map((file) => file.replace(/\.mjs$/, '')).sort();

function prepare(work, suite) {
  const seedDir = join(work, 'seed');
  mkdirSync(seedDir);
  execFileSync(native, ['migrate', '--data', seedDir], { stdio: 'ignore' });
  const db = open(join(seedDir, 'memoria.db'));
  try {
    suite.seed?.(db);
    db.pragma('wal_checkpoint(TRUNCATE)');
  } finally { db.close(); }
  return ['node', 'cpp'].map((side) => {
    const dir = join(work, side);
    cpSync(seedDir, dir, { recursive: true });
    return dir;
  });
}

function maskKeys(body, keys) {
  const parsed = JSON.parse(body);
  for (const key of keys) if (key in parsed) parsed[key] = `<${typeof parsed[key]}>`;
  return JSON.stringify(parsed);
}

const comparable = (response, item) => ({ ...response, body: maskNow(item.mask ? maskKeys(response.body, item.mask) : response.body) });

function report(title, expected, actual) {
  console.log(`FAIL ${title}`);
  console.log(`--- Node\n${JSON.stringify(expected, null, 1).slice(0, 4000)}\n--- C++\n${JSON.stringify(actual, null, 1).slice(0, 4000)}`);
}

function compareRows(paths) {
  const [expected, actual] = paths.map((path) => {
    const db = open(path, { readonly: true });
    try { return dumpRows(db); } finally { db.close(); }
  });
  let failures = 0;
  for (const table of new Set([...Object.keys(expected), ...Object.keys(actual)])) {
    if (isDeepStrictEqual(expected[table], actual[table])) continue;
    report(`DB の行: ${table}`, expected[table] ?? null, actual[table] ?? null);
    failures += 1;
  }
  return failures;
}

async function runSuite(name, suite) {
  const work = mkdtempSync(join(tmpdir(), `memoria-parity-`));
  const servers = [];
  let failures = 0;
  try {
    const [nodeDir, cppDir] = prepare(work, suite);
    servers.push(await startNodeServer({ serverDir, dataDir: nodeDir, env: suite.env }));
    servers.push(await startNativeServer(native, { serverDir, dataDir: cppDir, env: suite.env }));
    for (const item of suite.requests) {
      const [expected, actual] = (await Promise.all(servers.map((server) => send(server.port, item)))).map((response) => comparable(response, item));
      if (item.intended) expected.body = JSON.stringify(item.intended(JSON.parse(expected.body)));
      const title = `${name}: ${item.method ?? 'GET'} ${item.path}${item.note ? ` (${item.note})` : ''}`;
      if (!isDeepStrictEqual(expected, actual)) {
        report(title, expected, actual);
        failures += 1;
      } else if (args.verbose) console.log(`ok   ${title} → ${expected.status}`);
    }
    await Promise.all(servers.map((server) => server.stop()));
    failures += compareRows(servers.map((server) => server.dbPath));
    if (failures > 0) console.log(`--- C++ のログ\n${servers[1].log().slice(-3000)}`);
    console.log(`${failures === 0 ? 'ok  ' : 'FAIL'} ${name}: 要求 ${suite.requests.length} 個、違い ${failures} 個`);
  } finally {
    await Promise.all(servers.map((server) => server.stop()));
    rmSync(work, { recursive: true, force: true });
  }
  return failures;
}

let failures = 0;
for (const name of names) {
  const suite = await import(`./cases/${name}.mjs`);
  failures += await runSuite(name, suite);
  for (const variant of suite.variants ?? []) failures += await runSuite(`${name}/${variant.name}`, { env: suite.env, ...variant });
}
process.exitCode = failures === 0 ? 0 : 1;
