// 同じ data から起動した Node 版と C++ 版へ同じ要求を順に送り、応答と、最後の DB の中身を比べる。
//   node native/parity/http.mjs --native <memoria-server> [--server <server ディレクトリ>] [領域 ...]
// 要求は cases/<領域>.mjs に書く。export するもの:
//   requests: 送る要求の並び ({ method, path, headers, body, note })
//     intended(json): わざと変えた所。Node 版の応答をこの関数で直してから比べる
//     refused: C++ 版だけが断る要求 (接続元の条件)。Node 版には送らず、断ることだけを確かめる
//     intendedHeaders(headers): 同じく、見出しを直す
//     mask: 毎回変わる値の、本文の JSON のキー (いちばん外側だけ)。両方にあることだけを確かめる
//     rewrite(本文): 毎回変わるか、部品の違いで変わる文だけを、比べる前に両方で置き換える
//     until(json): 裏の処理を待つ。真になるまで同じ要求を送り直し、最後の応答を比べる
//     nextSecond: 秒が変わるまで待ってから送る。秒までの時刻で並ぶ一覧が、片方だけ秒をまたいで割れないように
//     patience: until を待つ長さ (ミリ秒。省けば 20 秒)
//     screen: C++ 版へは、この要求の代わりに画面のフォームを送る ({ path, form, … }。lib/screens.mjs)。応答は比べず、終わりの DB が同じことを確かめる。
//       path の無い要求なら、C++ 版の画面を開くだけ
//   seed(db, dir): 始める前の DB に入れる行と、data に置くファイル (省ける)
//   env: 両方のサーバに渡す環境変数 (省ける)
//   setup({ serverDir }): 偽の相手を立てる (省ける)。{ requests, env, check(), stop() } を返す。seed と fixRow も、相手の番地で変わるならここで返す
//     envs は [Node 版に足す環境変数, C++ 版に足す環境変数]。相手が状態を持つので、別々に立てるときに使う (省ける)
//     requests と watch はその中で作れる。env は両方に足す環境変数、check は見つけた違いの並びを返す (どちらも省ける)
//   fixRow(表, 行): 終わりの DB を比べる前に、まだ移していない処理が書く列を落とす。null を返した行は比べない (省ける)
//   files: 終わりに中身を比べる data の中のディレクトリ (省ける)
//   notices: true なら、偽の Push サービス (lib/fake-push.mjs) と購読を 1 つ足し、届いた知らせも比べる (省ける)
//   namedFiles: 同じく、名前も一緒に比べるディレクトリ (省ける)
//   watch(ports, servers): 要求を送る前に、両方の本体へ別の繋ぎ方をしておく (省ける)。{ finish() } を返す。finish は見つけた違いの並びを返す
//   ownSettings: 名前を書いた設定 (QUIET_SETTINGS) を、止めずに既定のままにする (省ける)
//   variants: 別の始め方で動かす組 [{ name, seed, requests }] (省ける)
import assert from 'node:assert/strict';
import { cpSync, mkdirSync, mkdtempSync, readdirSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual, parseArgs } from 'node:util';
import { execFileSync } from 'node:child_process';

import { dumpFiles, dumpNamedFiles, dumpRows, maskNow, send } from './lib/compare.mjs';
import { openWith } from './lib/db-shape.mjs';
import { startPush } from './lib/fake-push.mjs';
import { visitScreen } from './lib/screens.mjs';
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

// 起動して 25〜40 秒で外のページを見に行く仕事。動いてもよい領域だけが ownSettings に書く
const QUIET_SETTINGS = {
  'shopping.config': { defaultsVersion: 2, enabled: false, refreshHour: 7, maxItemsPerSource: 6, sources: [] },
  'release_watch.config': { defaultsVersion: 1, enabled: false, refreshHour: 6, versionsPerSource: 5, sources: [] },
  'weather.morning_briefing.enabled': false, // 7 時ちょうどに天気の相手へ聞きに行く
};

/** 本の巡回は起動の 1 分後に動き、LLM まで呼ぶ。長い領域の途中で始まらないように、今週の分は済んだことにしておく */
function skipWeeklyBooks(db, timeZone) {
  const today = new Date(`${new Date().toLocaleDateString('sv-SE', { timeZone })}T00:00:00Z`);
  const monday = new Date(today.getTime() - (today.getUTCDay() + 6) % 7 * 86_400_000).toISOString().slice(0, 10);
  db.prepare("INSERT OR IGNORE INTO app_settings (key, value) VALUES ('books.last_weekly_run', ?)").run(monday);
}

function prepare(work, suite, push) {
  const seedDir = join(work, 'seed');
  mkdirSync(seedDir);
  execFileSync(native, ['migrate', '--data', seedDir], { stdio: 'ignore' });
  const db = open(join(seedDir, 'memoria.db'));
  try {
    suite.seed?.(db, seedDir);
    skipWeeklyBooks(db, suite.env?.TZ ?? 'Asia/Tokyo');
    push?.seed(db, seedDir);
    for (const [key, value] of Object.entries(QUIET_SETTINGS)) {
      if (!suite.ownSettings?.includes(key)) db.prepare('INSERT OR IGNORE INTO app_settings (key, value) VALUES (?, ?)').run(key, JSON.stringify(value));
    }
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

const comparable = (response, item) => {
  const body = item.mask ? maskKeys(response.body, item.mask) : response.body;
  return { ...response, body: maskNow(item.rewrite?.(body) ?? body) };
};

function report(title, expected, actual) {
  console.log(`FAIL ${title}`);
  console.log(`--- Node\n${JSON.stringify(expected, null, 1).slice(0, Number(process.env.PARITY_SHOWN ?? 4000))}\n--- C++\n${JSON.stringify(actual, null, 1).slice(0, Number(process.env.PARITY_SHOWN ?? 4000))}`);
}

const DEFAULT_PATIENCE_MS = 20_000;
// 秒やミリ秒までの時刻で並ぶ一覧が、片方だけ別の並びにならないように: 同じ要求は同じ秒のうちに両方へ届け、続けて書く 2 つは別のミリ秒にする
const SECOND_MARGIN_MS = 100;
const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

async function waitForClock(item) {
  const left = 1000 - (Date.now() % 1000);
  if (item.nextSecond || left < SECOND_MARGIN_MS) await sleep(left + 1);
  else if ((item.method ?? 'GET') !== 'GET') await sleep(2);
}

async function sendUntil(port, item) {
  const deadline = Date.now() + (item.patience ?? DEFAULT_PATIENCE_MS);
  for (;;) {
    const response = await send(port, item);
    if (!item.until || item.until(JSON.parse(response.body))) return response;
    if (Date.now() > deadline) throw new Error(`${item.path}: 待っていた結果になりません\n${response.body.slice(0, 2000)}`);
    await sleep(100);
  }
}

function compareFiles(dataDirs, names, dump) {
  let failures = 0;
  for (const name of names) {
    const [expected, actual] = dataDirs.map((dir) => dump(join(dir, name)));
    if (isDeepStrictEqual(expected, actual)) continue;
    report(`ファイル: ${name}/`, expected, actual);
    failures += 1;
  }
  return failures;
}

function compareRows(paths, fixRow) {
  const [expected, actual] = paths.map((path) => {
    const db = open(path, { readonly: true });
    try { return dumpRows(db, fixRow); } finally { db.close(); }
  });
  let failures = 0;
  for (const table of new Set([...Object.keys(expected), ...Object.keys(actual)])) {
    if (isDeepStrictEqual(expected[table], actual[table])) continue;
    const only = (rows, others) => rows?.filter((row, index) => row !== others?.[index]) ?? null;
    report(`DB の行: ${table}`, only(expected[table], actual[table]), only(actual[table], expected[table]));
    failures += 1;
  }
  return failures;
}

/** 同じ操作を、Node 版は API へ、C++ 版は画面へ送る。見つけた違いの数を返す */
async function runScreen(name, [node, cpp], item) {
  await waitForClock(item);
  if (item.path) await sendUntil(node.port, item);
  const problems = await visitScreen(cpp.port, item.screen);
  const title = `${name}: 画面 ${item.screen.form || item.screen.files ? 'POST' : 'GET'} ${item.screen.path}${item.note ? ` (${item.note})` : ''}`;
  for (const problem of problems) console.log(`FAIL ${title}: ${problem}`);
  if (problems.length === 0 && args.verbose) console.log(`ok   ${title}`);
  return problems.length;
}

/** C++ 版が接続元の条件 (http/same_machine.hpp) で断る要求。Node 版には送らない */
async function runRefused(name, cpp, item) {
  const { status, body } = await send(cpp.port, item);
  if (status === 403 && body === '{"error":"same-machine access required"}') return 0;
  console.log(`FAIL ${name}: 断るはずの ${item.method ?? 'GET'} ${item.path}${item.note ? ` (${item.note})` : ''} → ${status} ${body.slice(0, 200)}`);
  return 1;
}

/** /api の応答を読んでよいと答える相手は、C++ 版ではこの端末の拡張機能だけ (接続元の条件) */
function withKnownReaders(headers, item) {
  const { 'access-control-allow-origin': open, ...rest } = headers;
  const { origin = '', host = 'localhost' } = item.headers ?? {};
  if (!open || !/^(chrome|moz)-extension:/.test(origin) || !/^(localhost|127\.|\[::1\])/.test(host)) return rest;
  return { ...rest, 'access-control-allow-origin': origin, vary: [rest.vary, 'Origin'].filter(Boolean).join(', ') };
}

async function runSuite(name, suite) {
  const work = mkdtempSync(join(tmpdir(), `memoria-parity-`));
  const servers = [];
  let failures = 0;
  let outside = null;
  const push = suite.notices ? await startPush() : null;
  try {
    outside = await suite.setup?.({ serverDir }) ?? null;
    // 断る要求は最後にまとめる。C++ 版にだけ残る失敗の記録が、ほかの行の番号をずらさないように
    const [refusals, usual] = [true, false].map((wanted) => (outside?.requests ?? suite.requests).filter((item) => Boolean(item.refused) === wanted));
    const requests = [...usual, ...refusals];
    const fixRow = outside?.fixRow ?? suite.fixRow ?? ((_table, row) => row);
    const refusedPaths = new Set(refusals.map((item) => `${item.method ?? 'GET'} ${item.path.split('?')[0]}`));
    const fixAll = (table, row) => (table === 'app_http_errors' && row.status === 403 && refusedPaths.has(`${row.method} ${row.path}`) ? null : fixRow(table, row));
    const [nodeDir, cppDir] = prepare(work, { ...suite, ...outside }, push);
    const env = { ...suite.env, ...outside?.env, ...push?.env };
    const [nodeEnv, cppEnv] = outside?.envs ?? [];
    servers.push(await startNodeServer({ serverDir, dataDir: nodeDir, env: { ...env, ...nodeEnv } }));
    servers.push(await startNativeServer(native, { serverDir, dataDir: cppDir, env: { ...env, ...cppEnv } }));
    const watching = await (outside?.watch ?? suite.watch)?.(servers.map((server) => server.port), servers);
    for (const item of requests) {
      if (item.screen) {
        failures += await runScreen(name, servers, item);
        continue;
      }
      if (item.refused) {
        failures += await runRefused(name, servers[1], item);
        continue;
      }
      await waitForClock(item);
      const [expected, actual] = (await Promise.all(servers.map((server) => sendUntil(server.port, item)))).map((response) => comparable(response, item));
      expected.headers = withKnownReaders(expected.headers, item);
      if (item.intended) expected.body = JSON.stringify(item.intended(JSON.parse(expected.body)));
      if (item.intendedHeaders) expected.headers = item.intendedHeaders(expected.headers);
      const title = `${name}: ${item.method ?? 'GET'} ${item.path}${item.note ? ` (${item.note})` : ''}`;
      if (!isDeepStrictEqual(expected, actual)) {
        report(title, expected, actual);
        failures += 1;
      } else if (args.verbose) console.log(`ok   ${title} → ${expected.status}`);
    }
    await push?.settle();
    for (const problem of await watching?.finish() ?? []) {
      console.log(`FAIL ${name}: ${problem}`);
      failures += 1;
    }
    await Promise.all(servers.map((server) => server.stop()));
    failures += compareRows(servers.map((server) => server.dbPath), fixAll);
    failures += compareFiles([nodeDir, cppDir], suite.files ?? [], dumpFiles);
    failures += compareFiles([nodeDir, cppDir], suite.namedFiles ?? [], dumpNamedFiles);
    for (const problem of [...outside?.check?.() ?? [], ...push?.check() ?? []]) {
      console.log(`FAIL ${name}: 外への要求: ${problem}`);
      failures += 1;
    }
    if (failures > 0) console.log(`--- C++ のログ\n${servers[1].log().slice(-3000)}`);
    console.log(`${failures === 0 ? 'ok  ' : 'FAIL'} ${name}: 要求 ${requests.length} 個、違い ${failures} 個${push ? `、届いた知らせ ${push.received.length / 2} 件` : ''}`);
    if (args.verbose) for (const notice of new Set(push?.received)) console.log(`     ${notice}`);
  } finally {
    await Promise.all(servers.map((server) => server.stop()));
    await outside?.stop?.();
    await push?.stop();
    rmSync(work, { recursive: true, force: true });
  }
  return failures;
}

let failures = 0;
for (const name of names) {
  const suite = await import(`./cases/${name}.mjs`);
  failures += await runSuite(name, suite);
  for (const variant of suite.variants ?? []) failures += await runSuite(`${name}/${variant.name}`, { env: suite.env, files: suite.files, namedFiles: suite.namedFiles, fixRow: suite.fixRow, watch: suite.watch, notices: suite.notices, ownSettings: suite.ownSettings, ...variant });
}
process.exitCode = failures === 0 ? 0 : 1;
