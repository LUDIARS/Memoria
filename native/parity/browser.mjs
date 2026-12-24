// 本物の Chrome で、C++ 版の全部の画面を PC とスマホの幅で開き、画像に残す。CSP に止められたもの・JS の例外・読み込めないファイル・横のはみ出しがあれば FAIL。
// フォームの Origin・部分の差し替え・確かめの窓・Service Worker は lib/browser-checks.mjs
//   node native/parity/browser.mjs --native <memoria-server> --out <画像の置き場> [--server <server ディレクトリ>] [組 ...]
// 組は shots/<名前>.mjs (作り物のデータと、始めに開く番地。そこからリンクをたどる)・empty (何も入っていない DB で、全部のタブ)・checks (動き)。
// Chrome は PATH から探す (MEMORIA_CHROME で指せる)。無ければ失敗にする。外へは出ない
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, readdirSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';

import { CHECKS, checkTheTool, seedChecks } from './lib/browser-checks.mjs';
import { BrowserPage, SIZES } from './lib/browser-page.mjs';
import { findChrome, startChrome } from './lib/chrome.mjs';
import { openWith } from './lib/db-shape.mjs';
import { startActio } from './lib/fake-actio.mjs';
import { NO_CLAUDE } from './lib/fake-llm-api.mjs';
import { listScreens } from './lib/screen-list.mjs';
import { startNativeServer } from './lib/servers.mjs';

const here = dirname(fileURLToPath(import.meta.url));
const { values: args, positionals } = parseArgs({ allowPositionals: true, options: { native: { type: 'string' }, server: { type: 'string' }, out: { type: 'string' } } });
assert(args.native && args.out, '--native <memoria-server> と --out <画像の置き場> が要ります');
const native = resolve(args.native);
const out = resolve(args.out);
const serverDir = resolve(args.server ?? join(here, '..', '..', 'server'));
const chrome = findChrome();
assert(chrome, 'Chrome がありません (MEMORIA_CHROME に実行ファイルを書く)');

const AT_ONCE = 3;
const NOWHERE = 'http://127.0.0.1:9';
// 種に書いてあれば、そちらを使う。本物の LLM の CLI は起こさず、起動してすぐ外へ聞きに行く仕事も止める
const QUIET_SETTINGS = {
  ...NO_CLAUDE, 'rss.enabled': '0', 'weather.morning_briefing.enabled': 'false', 'books.last_weekly_run': '9999-12-31',
  'shopping.config': JSON.stringify({ defaultsVersion: 2, enabled: false, refreshHour: 7, maxItemsPerSource: 6, sources: [] }),
  'release_watch.config': JSON.stringify({ defaultsVersion: 1, enabled: false, refreshHour: 6, versionsPerSource: 5, sources: [] }),
};
/** 画面は出たまま、中の一部だけが「つながりません」になる番地。相手を立てていない組で出る */
const NO_PARTNER = /^読み込めない: 502 \/ui\/notes\/content$/;

/** 番地のパスが、その組の始めの番地のどれかと同じか、その下か */
const isUnder = (parents, path) => parents.some((parent) => `${path.split('?')[0]}/`.startsWith(`${parent}/`));

async function groupOf(name) {
  if (name === 'empty') return { seed() {}, starts: ['/ui/database/bookmarks', '/ui/tutorial'], isWanted: (path) => !path.includes('?'), setup: async () => { const actio = await startActio(); return { env: { ACTIO_URL: actio.base }, stop: actio.stop }; } };
  if (name === 'checks') return { seed: seedChecks, starts: [] };
  const { seed, setup, pages } = await import(`./shots/${name}.mjs`);
  const areas = pages.map(({ path }) => path.split('?')[0]);
  return { seed, setup, starts: pages.map(({ path }) => path), names: new Map(pages.map((page) => [page.path, page.name])), isWanted: (path) => isUnder(areas, path) };
}

const failures = [];
const outside = new Set();
function report(group, title, problems) {
  for (const problem of problems) {
    failures.push(`${group}: ${title}: ${problem}`);
    console.log(`FAIL ${group}: ${title}: ${problem}`);
  }
}

async function openScreens(browser, base, name, { screens, names }) {
  for (const [kind, size] of Object.entries(SIZES)) {
    const page = await BrowserPage.open(browser, base, { size });
    for (const [index, path] of screens.entries()) {
      const title = `${path} (${kind})`;
      try {
        await page.goto(path);
        const overflow = await page.overflow();
        const wrong = page.problems.filter((problem) => !NO_PARTNER.test(problem));
        report(name, title, [...wrong, ...overflow ? [`横にはみ出している: ${overflow}`] : []]);
        const label = names?.get(path) ?? path.replace(/^\/ui\//, '').replace(/[^\w-]+/g, '-').slice(0, 60);
        await page.shoot(join(out, `${name}-${String(index + 1).padStart(2, '0')}-${label}-${kind}.png`));
      } catch (error) {
        report(name, title, [error.message]);
      }
    }
    for (const origin of page.outside) outside.add(origin);
    await page.close();
  }
}

async function runChecks(browser, base, db, work) {
  for (const [title, check] of [['道具が失敗を見つける', checkTheTool], ...Object.entries(CHECKS)]) {
    const pages = [];
    const open = async (path, options) => {
      pages.push(await BrowserPage.open(browser, base, options));
      await pages.at(-1).goto(path);
      return pages.at(-1);
    };
    const problems = [];
    try {
      await check({ open, base, db, work });
    } catch (error) {
      problems.push([error.message, ...error.stack.split('\n').filter((line) => line.includes('browser-checks.mjs'))].join('\n'));
      await pages.at(-1)?.shoot(join(out, `FAIL-checks-${failures.length + 1}.png`)).catch(() => {});
    }
    for (const page of pages) {
      problems.push(...page.problems);
      await page.close().catch(() => {});
    }
    report('checks', title, problems);
    if (problems.length === 0) console.log(`ok   checks: ${title}`);
  }
}

async function runGroup(name) {
  const startedAt = Date.now();
  const group = await groupOf(name);
  const work = mkdtempSync(join(tmpdir(), 'memoria-browser-'));
  const [dataDir, home] = ['data', 'home'].map((one) => join(work, one));
  for (const dir of [dataDir, home]) mkdirSync(dir);
  const partner = await group.setup?.();
  let server = null;
  let browser = null;
  let db = null;
  try {
    execFileSync(native, ['migrate', '--data', dataDir], { stdio: 'ignore' });
    db = openWith(serverDir)(join(dataDir, 'memoria.db'));
    group.seed(db, dataDir);
    const add = db.prepare('INSERT OR IGNORE INTO app_settings (key, value) VALUES (?, ?)');
    for (const [key, value] of Object.entries(QUIET_SETTINGS)) add.run(key, value);
    server = await startNativeServer(native, { serverDir, dataDir, env: { HOME: home, MEMORIA_DUCKDUCKGO_BASE: NOWHERE, MEMORIA_BING_BASE: NOWHERE, ...partner?.env } });
    const base = `http://localhost:${server.port}`;
    browser = await startChrome(chrome);
    if (name === 'checks') await runChecks(browser, base, db, work);
    else {
      const { screens, problems } = await listScreens(base, group.starts, group.isWanted);
      report(name, 'リンク', problems);
      await openScreens(browser, base, name, { screens, names: group.names });
      console.log(`${name}: ${screens.length} 画面 × ${Object.keys(SIZES).length}、${((Date.now() - startedAt) / 1000).toFixed(1)} 秒`);
    }
  } catch (error) {
    report(name, '組', [`${error.stack}\n${server?.log().slice(-2000) ?? ''}`]);
  } finally {
    await browser?.stop();
    db?.close();
    await server?.stop();
    await partner?.stop();
    rmSync(work, { recursive: true, force: true });
  }
}

mkdirSync(out, { recursive: true });
const waiting = positionals.length > 0 ? positionals : ['checks', 'empty', ...readdirSync(join(here, 'shots')).map((file) => file.replace(/\.mjs$/, ''))];
await Promise.all(Array.from({ length: AT_ONCE }, async () => { while (waiting.length > 0) await runGroup(waiting.shift()); }));
if (outside.size > 0) console.log(`止めた外への要求: ${[...outside].sort().join(' ')}`);
console.log(failures.length === 0 ? '全部の画面が開きました' : `FAIL ${failures.length} 個`);
process.exitCode = failures.length === 0 ? 0 : 1;
