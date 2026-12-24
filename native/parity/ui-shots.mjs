// 前の画面と新しい画面を、同じ作り物のデータで開いて、並べた画像にする (左が前、右が新しいほう)。PC の幅とスマホの幅。
//   MEMORIA_PLAYWRIGHT=<playwright を入れたディレクトリ> node native/parity/ui-shots.mjs --native <memoria-server> --out <置き場> [--server <server ディレクトリ>] [組 ...]
// 組は shots/<名前>.mjs。Playwright と Chromium はリポの依存に入れない。無ければ何もせずに終わる
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { cpSync, mkdirSync, mkdtempSync, readdirSync, rmSync } from 'node:fs';
import { createRequire } from 'node:module';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';

import { openWith } from './lib/db-shape.mjs';
import { startNativeServer, startNodeServer } from './lib/servers.mjs';

const here = dirname(fileURLToPath(import.meta.url));
const { values: args, positionals } = parseArgs({ allowPositionals: true, options: { native: { type: 'string' }, server: { type: 'string' }, out: { type: 'string' } } });
assert(args.native && args.out, '--native <memoria-server> と --out <置き場> が要ります');
const native = resolve(args.native);
const out = resolve(args.out);
const serverDir = resolve(args.server ?? join(here, '..', '..', 'server'));

const SIZES = { pc: { width: 1280, height: 900 }, phone: { width: 390, height: 844 } };
const SETTLE_MS = 800;		// 読み込みと、短い動きが終わるまで

async function launch() {
  try {
    const { chromium } = createRequire(join(resolve(process.env.MEMORIA_PLAYWRIGHT ?? here), 'x.js'))('playwright');
    return await chromium.launch();
  } catch (error) {
    console.log(`skip ui-shots: ブラウザがありません (${error.message.split('\n')[0]})`);
    process.exit(0);
  }
}

async function shoot(browser, size, address, clicks = []) {
  const page = await browser.newPage({ viewport: size, serviceWorkers: 'block', locale: 'ja-JP' });
  await page.addInitScript(() => localStorage.setItem('memoria.tutorial.shown', '1'));		// 初めての端末に出る案内で、画面を覆わない
  const problems = [];
  page.on('pageerror', (error) => problems.push(error.message));
  page.on('console', (message) => { if (message.type() === 'error') problems.push(message.text()); });		// CSP に止められたものも、ここに出る
  try {
    await page.goto(address);
    await page.waitForTimeout(SETTLE_MS);
    for (const selector of clicks) {
      // 狭い画面では、前の画面のタブが「⋯」に隠れていることがある
      await page.evaluate((found) => document.querySelector(found)?.click(), selector);
      await page.waitForTimeout(SETTLE_MS);
    }
    const isWide = await page.evaluate(() => document.documentElement.scrollWidth > document.documentElement.clientWidth);
    return { image: await page.screenshot(), problems: isWide ? [...problems, '横にはみ出している'] : problems };
  } finally {
    await page.close();
  }
}

async function sideBySide(browser, size, images, path) {
  const gap = 16;
  const page = await browser.newPage({ viewport: { width: size.width * 2 + gap, height: size.height } });
  const tags = images.map((image) => `<img src="data:image/png;base64,${image.toString('base64')}">`).join('');
  await page.setContent(`<style>body{margin:0;display:flex;gap:${gap}px;background:#888}</style>${tags}`);
  await page.screenshot({ path });
  await page.close();
}

const browser = await launch();
mkdirSync(out, { recursive: true });
const groups = positionals.length > 0 ? positionals : readdirSync(join(here, 'shots')).map((file) => file.replace(/\.mjs$/, ''));
let failures = 0;
for (const group of groups) {
  // setup() は、相手の代わり (Actio など) を立てて { env, stop } を返す (省ける)
  const { seed, pages, setup } = await import(`./shots/${group}.mjs`);
  const outside = await setup?.();
  const work = mkdtempSync(join(tmpdir(), 'memoria-ui-shots-'));
  const servers = [];
  try {
    const [before, after] = ['before', 'after'].map((name) => join(work, name));
    execFileSync(native, ['migrate', '--data', before], { stdio: 'ignore' });
    const db = openWith(serverDir)(join(before, 'memoria.db'));
    // 始めの案内 (チュートリアル) が前の画面を覆わないようにする
    db.prepare("INSERT OR REPLACE INTO app_settings (key, value) VALUES ('tutorial.completed_at', '2026-01-01T00:00:00Z')").run();
    seed(db, before);
    db.pragma('wal_checkpoint(TRUNCATE)');
    db.close();
    cpSync(before, after, { recursive: true });
    servers.push(await startNodeServer({ serverDir, dataDir: before, env: outside?.env }), await startNativeServer(native, { serverDir, dataDir: after, env: outside?.env }));
    for (const { name, path, clicks } of pages) {
      for (const [kind, size] of Object.entries(SIZES)) {
        const old = await shoot(browser, size, `http://localhost:${servers[0].port}/`, clicks);
        const made = await shoot(browser, size, `http://localhost:${servers[1].port}${path}`);
        const file = join(out, `${group}-${name}-${kind}.png`);
        await sideBySide(browser, size, [old.image, made.image], file);
        for (const problem of made.problems) console.log(`FAIL ${name} (${kind}): ${problem}`);
        failures += made.problems.length;
        console.log(file);
      }
    }
  } finally {
    await Promise.all(servers.map((server) => server.stop()));
    await outside?.stop();
    rmSync(work, { recursive: true, force: true });
  }
}
await browser.close();
process.exitCode = failures === 0 ? 0 : 1;
