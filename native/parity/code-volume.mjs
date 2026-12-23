// コードの変更量の集計 (npm run code-volume と memoria-server code-volume) を、同じ偽の GitHub を相手に動かし、画面への出力・書いたファイル・届いた要求を比べる。
//   node native/parity/code-volume.mjs --native <memoria-server> [--server <server ディレクトリ>]
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { once } from 'node:events';
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { text } from 'node:stream/consumers';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual, parseArgs } from 'node:util';

import { maskNow } from './lib/compare.mjs';
import { FAKE_GH } from './lib/servers.mjs';

const here = dirname(fileURLToPath(import.meta.url));
const { values: args } = parseArgs({ options: { native: { type: 'string' }, server: { type: 'string' } } });
assert(args.native, '--native <memoria-server> が要ります');
const native = resolve(args.native);
const serverDir = resolve(args.server ?? join(here, '..', '..', 'server'));

const shaOf = (n) => n.toString(16).padStart(40, '0');
const file = (filename, additions, deletions) => ({ filename, additions, deletions });
const commit = (date, files, stats = { additions: 11, deletions: 4 }) => ({ sha: 'x', commit: { author: { date } }, stats, files });
const plenty = (count) => Array.from({ length: count }, (_, index) => file(`f${index}.ts`, 1, 0));
const COMMITS = {
  1: ['o/a', commit('2026-01-02T03:04:05Z', [file('a.ts', 1234567, 5), file('README.md', 9, 9), file('dist/x.js', 9, 9)], { additions: 1234600, deletions: 30 })],
  2: ['o/a', commit('2025-12-31T15:00:00Z', [file('b.cpp', 3, 1)])], 3: ['o/a', commit('2025-12-31T14:59:59Z', [file('b.cpp', 100, 1)])], 4: ['o/<b>&"\'', commit('2026-01-31T23:00:00+09:00', [file('b.py', 7), { additions: 1 }, file('', 1, 1)], {})],
  5: ['o/secret', commit('2026-01-10T00:00:00Z', [file('b.rs', 50, 50)])], 6: ['o/gone', commit('2026-01-11T00:00:00Z', [file('b.go', 40, 1)])], 7: ['o/c', commit('2026-01-12T00:00:00Z', [file('c.txt', 40, 1)], { additions: 100, deletions: 1 })],
  8: ['o/d', commit('2026-01-13T00:00:00Z', undefined, undefined)], 9: ['o/big', commit('2026-02-13T00:00:00Z', plenty(300))], 10: ['o/e', commit('2026-01-14T00:00:00Z', [])], 11: ['x/excluded', commit('2026-01-14T00:00:00Z', [])],
  12: ['o/no-date', { commit: {} }],
};
const hit = (n, repo = COMMITS[n][0]) => ({ sha: shaOf(n), repository: { full_name: repo } });
/** 検索の答え。[本人, 範囲の始まり, 番号...] */
const HITS = [
  ['author:me', '2025-12-31', 1, 2, 3, 4], ['author:me', '2026-01-07', 5, 6, 7, 8, 10, 11], ['author-email:a+b@x.test', '2025-12-31', 2, 1], ['author:me', '2026-02-07', 9], ['author:broken', '2025-12-31', 12],
];

const received = [];
const server = createServer((req, res) => {
  const url = new URL(req.url, 'http://fake.test');
  received.push(JSON.stringify([req.method, req.url, ...['authorization', 'accept', 'x-github-api-version', 'user-agent'].map((name) => req.headers[name])]));
  const reply = (body, status = 200, headers = {}) => { res.writeHead(status, headers); res.end(typeof body === 'string' ? body : JSON.stringify(body)); };
  // 同じ要求の 1 度目だけ、上限に当たったことにする
  const isFirst = received.filter((one) => one === received.at(-1)).length === 1;
  if (url.pathname === '/search/commits') {
    const words = url.searchParams.get('q');
    const page = Number(url.searchParams.get('page'));
    if (words.startsWith('author:busy ')) { // 1 週間では多すぎる。1 日ずつでも、2 日目だけは多すぎる
      const isDay = /date:(\S+)\.\.\1 /.test(words);
      return reply(isDay && !words.includes('2026-01-03..') ? { total_count: 0, items: [] } : { total_count: 1001, items: [] });
    }
    if (words.startsWith('author:pages ')) return reply(words.includes('date:2025-12-31') ? { total_count: 150, items: Array.from({ length: page === 1 ? 100 : 50 }, () => hit(1)) } : {});
    if (words.startsWith('author:refused ')) return reply('{"message":"x"}', 422);
    const found = HITS.find(([author, from]) => words.startsWith(`${author} author-date:${from}..`))?.slice(2) ?? [];
    return reply({ total_count: found.length, items: [...found.map((n) => hit(n)), ...(found.length > 5 ? [{ sha: '' }, { sha: 'x' }, {}] : [])] });
  }
  if (url.pathname.includes('/commits/')) {
    const n = Number.parseInt(url.pathname.split('/').at(-1), 16);
    if (n === 5 && isFirst) return reply('{}', 403, { 'retry-after': '1' });
    if (n === 6 && isFirst) return reply('{}', 429, { 'x-ratelimit-reset': '1' });
    return reply(COMMITS[n][1]);
  }
  if (url.pathname === '/repos/o/secret') return reply({ private: true });
  if (url.pathname === '/repos/o/gone') return reply({}, 404);
  return reply({ private: false });
});

const JANUARY = ['--months', '2026-01', '--author', 'me'];
const outputs = ['--out', '<dir>/out/report.html', '--json', '<dir>/out/report.json', '--cache', '<dir>/cache/commits.json'];
/** [名前, 引数の並び (続けて動かす), 環境変数] */
const RUNS = [
  ['引数なし', [[]]], ['値なし', [['--months']]], ['次も名前', [['--months', '--author']]], ['知らない名前', [['--x', 'y']]], ['月の形', [['--months', '2026-13', '--author', 'me'], ['--months', '2026-1', '--author', 'me'], ['--months', ' ,', '--author', 'me']]],
  ['本人なし', [['--months', '2026-01']]], ['正規表現', [[...JANUARY, '--exclude-repo', '(']]],
  ['集計と、控えを使う 2 回目', [['--months', ' 2026-02 ,2026-01,2026-01', '--author', 'me', '--author-email', 'a+b@x.test', '--exclude-repo', '^x/', ...outputs], ['--months', '2026-01', '--author', 'me', ...outputs]]],
  ['コミットの無い月', [['--months', '2024-02', '--author', 'nobody', ...outputs]], { GITHUB_TOKEN: 'env-token' }], ['1,000 件を超える', [['--months', '2026-01', '--author', 'busy', ...outputs]], { MEMORIA_GH_TOKEN: 'own', GITHUB_TOKEN: 'x' }],
  ['検索のページ', [['--months', '2026-01', '--author', 'pages', ...outputs]], { FAKE_GH_TOKEN: '' }], ['断られる', [['--months', '2026-01', '--author', 'refused', ...outputs]]], ['日付の無いコミット', [['--months', '2026-01', '--author', 'broken', ...outputs]]],
  ['古い版の控え', [[...JANUARY, ...outputs]], {}, '{"version":1,"commits":[{"sha":"x"}]}'], ['読める控え', [[...JANUARY, ...outputs]], {}, JSON.stringify({ version: 2, commits: [{ sha: shaOf(1), repo: 'o/kept', authoredAt: '2026-01-05T00:00:00Z', additions: 5, deletions: 6, files: [], filesTruncated: true, more: 1 }] })],
];

server.listen(0, '127.0.0.1');
await once(server, 'listening');
const base = `http://127.0.0.1:${server.address().port}`;
const shim = new URL('./fixtures/github-shim.mjs', import.meta.url).href;

async function run(side, dir, line, env) {
  const own = line.map((arg) => arg.replace('<dir>', dir));
  const [command, start] = side === 'node' ? [process.execPath, ['--import', 'tsx', '--import', shim, 'scripts/code-volume.ts']] : [native, ['code-volume']];
  const child = spawn(command, [...start, ...own], {
    cwd: serverDir, stdio: ['ignore', 'pipe', 'pipe'],
    env: { PATH: `${FAKE_GH}:${process.env.PATH}`, HOME: process.env.HOME, TZ: 'America/New_York', FAKE_GH_TOKEN: 'gh-token', ...env, MEMORIA_GITHUB_API_BASE: base },
  });
  const [out, errors] = await Promise.all([text(child.stdout), text(child.stderr), once(child, 'exit')]);
  const files = Object.fromEntries(['out/report.html', 'out/report.json', 'cache/commits.json'].map((name) => [name, existsSync(join(dir, name)) ? maskNow(readFileSync(join(dir, name), 'utf8')) : null]));
  return { code: child.exitCode, out, errors: errors.replaceAll('https://api.github.com', base).replaceAll('npm run code-volume --', 'memoria-server code-volume'), files };
}

let failures = 0;
for (const [name, lines, env = {}, cache] of RUNS) {
  const work = mkdtempSync(join(tmpdir(), 'memoria-code-volume-'));
  try {
    const results = {};
    const requests = {};
    for (const side of ['node', 'cpp']) {
      const dir = join(work, side);
      mkdirSync(join(dir, 'cache'), { recursive: true });
      if (cache) writeFileSync(join(dir, 'cache', 'commits.json'), cache);
      received.length = 0;
      results[side] = [];
      for (const line of lines) results[side].push(await run(side, dir, line, env));
      requests[side] = [...received];
    }
    const isSame = isDeepStrictEqual(results.node, results.cpp) && isDeepStrictEqual(requests.node, requests.cpp);
    console.log(`${isSame ? 'ok  ' : 'FAIL'} ${name}: ${lines.length} 回、要求 ${requests.cpp.length} 個`);
    if (isSame) continue;
    failures += 1;
    for (const side of ['node', 'cpp']) console.log(`--- ${side}\n${JSON.stringify([results[side], requests[side]], null, 1).slice(0, Number(process.env.PARITY_SHOWN ?? 4000))}`);
  } finally { rmSync(work, { recursive: true, force: true }); }
}
server.close();
server.closeAllConnections();
process.exitCode = failures === 0 ? 0 : 1;
