// 見比べの道具の Node 側 (C++ 側は native/parity/probe/main.cpp)。server/ を作業ディレクトリにして tsx の上で動かす
import { readFileSync, writeFileSync } from 'node:fs';
import { syncBuiltinESMExports } from 'node:module';
import { join } from 'node:path';
import { text } from 'node:stream/consumers';
import { pathToFileURL } from 'node:url';

const load = (path) => import(pathToFileURL(join(process.cwd(), path)).href);
const { loadLlmConfigFromSettings, runLlm } = await load('llm.ts');
const { FifoQueue } = await load('queue.ts');
const input = JSON.parse(await text(process.stdin));

// 本物の api.openai.com へは行かせない
const realFetch = globalThis.fetch;
const sent = [];
globalThis.fetch = (url, init) => {
  const response = realFetch(String(url).replace('https://api.openai.com/v1', input.openaiBaseUrl), init);
  sent.push(response);
  return response;
};
console.error = () => {};

const runs = [];
for (const { settings, ...run } of input.runs) {
  loadLlmConfigFromSettings(settings);
  runs.push(await runLlm(run).then((reply) => ({ reply }), (error) => ({ error: error.message })));
}

async function runQueue({ historyLimit, jobs }) {
  const queue = new FifoQueue({ historyLimit });
  let open;
  const opened = new Promise((resolve) => { open = resolve; });
  const finished = jobs.map(({ meta, error }) => queue.enqueue(async () => {
    await opened;
    if (error) throw new Error(error);
  }, meta));
  while (!queue.running) await new Promise((resolve) => setTimeout(resolve, 1));
  const during = queue.snapshot();
  open();
  await Promise.all(finished);
  return [during, queue.snapshot()];
}

async function runBackground({ dataDir, sql, jobs }) {
  const [{ openDb, getAppSettings }, { makeQueues }] = [await load('db.ts'), await load('lib/queues.ts')];
  console.log = () => {};
  const db = openDb(join(dataDir, 'memoria.db'));
  db.exec(sql);
  loadLlmConfigFromSettings(getAppSettings(db));
  const queues = makeQueues({ db, htmlDir: dataDir, mealDir: dataDir });
  for (const [kind, ...args] of jobs) ({ page: queues.maybeQueuePageMetadata, domain: queues.maybeQueueDomain, application: queues.maybeQueueApplication })[kind](...args);
  const working = [queues.pageMetadataQueue, queues.domainCatalogQueue, queues.applicationCatalogQueue];
  while (working.some((queue) => queue.depth > 0)) await new Promise((resolve) => setTimeout(resolve, 5));
  db.close();
  return working.map((queue) => queue.snapshot().history.map(({ enqueuedAt, startedAt, finishedAt, ...rest }) => rest));
}

const texts = input.texts && await load('claude.ts').then(({ htmlToText }) => input.texts.map(htmlToText));
// 小さなファイルは皆で使う入れ物に読み込まれ、終わりの先まで読めてしまう。本体が受け取るときと同じく、1 枚ずつの入れ物に写す
const readPhoto = (path) => Buffer.from(Uint8Array.from(readFileSync(path)).buffer);
const photos = input.photos && await load('meals.ts').then(({ extractPhotoMeta }) => Promise.all(input.photos.map((path) => extractPhotoMeta(readPhoto(path)))));
const shops = input.shops && await load('shopping/parser.ts').then(({ parseShoppingOffers }) => input.shops.map(({ html, source, query }) => (
  parseShoppingOffers(html, source, source.pageUrl, { query, observedAt: '2026-01-02T03:04:05.678Z' }))));
const forms = input.forms?.map((form) => form.normalize('NFKC'));
const patterns = input.patterns?.map(([source, texts]) => {
  try {
    const pattern = new RegExp(source);
    return texts.map((text) => pattern.test(text));
  } catch (error) { return error.message; }
});
const checks = input.checks && await Promise.all([load('ai-hub/notion-transfer-check.ts'), load('ai-hub/project-confidentiality.ts'), load('ai-hub/notion-transfer-report.ts')]).then(([{ checkNotionTransfer }, { collectProjectNamesFromSourceRefs }, { buildNotionTransferReport, formatNotionTransferReport }]) => {
  const all = input.checks.map(({ title, body, sources, terms, known }, index) => (
    checkNotionTransfer({ id: index + 1, title, body_md: body, source_refs: sources }, terms, collectProjectNamesFromSourceRefs(known.map((source_refs) => ({ source_refs }))))));
  const report = buildNotionTransferReport(all, 3);
  return [...all.map(({ disposition, findings }) => ({ disposition, findings: findings.map(({ check, field, rule, index }) => [check, field, rule, index]) })), report, formatNotionTransferReport(report)];
});
const pages = input.pages && await Promise.all([load('parsers/index.ts'), load('tabula/bookmark-document.ts')]).then(([{ reparseHtml }, { bookmarkDocument }]) => input.pages.map((html) => [
  ...['chatgpt', 'claude', 'gemini', 'other'].map((chat_source) => reparseHtml('', html, { kind: 'chat', chat_source })).map(({ title, messages }) => [title, messages]),
  ...[reparseHtml('', html, { kind: 'notion' })].map(({ title, blocks }) => [title, blocks]), bookmarkDocument({ url: 'u', title: 't', memo: '', summary: null }, html).elements,
]));
// 発売日と出版社は使われないので、題名・著者・ISBN だけを比べる
const books = input.books && await Promise.all(['bib', 'import-parse', 'llm-bib', 'suggest-prompt'].map((name) => load(`books/${name}.ts`))).then(([bib, { parseReadingRecords }, { parseBibOutput }, { parseSuggestOutput }]) => input.books.map(({ name, file, reply }) => {
  if (name !== undefined) return [bib.titleKey(name), bib.guessSeries(name), bib.normalizeDate(name), bib.normalizeIsbn13(name), bib.cleanAuthors([name])];
  if (file !== undefined) return ['auto', 'csv', 'clippings'].map((format) => parseReadingRecords(file, format));
  const guess = parseBibOutput(reply, '聞いた題名');
  return [guess && [guess.title, guess.authors, guess.isbn13], parseSuggestOutput(reply)];
}));
const rails = input.rails && await load('rail-status/parser.ts').then(({ parseKantoPage }) => input.rails.map((html) => { try { return parseKantoPage(html); } catch { return null; } }));
const walks = input.walks && await Promise.all([load('db.ts'), load('home-presence/evaluate.ts')]).then(([{ openDb, getAppSettings, setAppSettings }, { evaluatePresence }]) => input.walks.map(({ config, radius, steps }) => {
  const db = openDb(':memory:');
  setAppSettings(db, { 'features.home_presence.config': JSON.stringify(config) });
  db.prepare("INSERT INTO work_locations (name, latitude, longitude, is_home, radius_m) VALUES ('家', 35, 139, 1, ?)").run(radius);
  const add = db.prepare("INSERT INTO gps_locations (user_id, recorded_at, lat, lon, accuracy_m) VALUES ('me', ?, ?, 139, ?)");
  const seen = steps.map(({ now, at, lat, accuracy }) => {
    add.run(new Date(at).toISOString(), lat, accuracy);
    return [evaluatePresence(db, now).event, getAppSettings(db)['features.home_presence.state'] ?? ''];
  });
  db.close();
  return seen;
}));
// プロセスとソケットの一覧は PowerShell の代わりのもの、逆引きは表から答える
const packets = input.packets && await (async () => {
  writeFileSync(join(process.env.PATH.split(':')[0], 'powershell.exe'), '#!/bin/sh\ncat "$FAKE_CONNECTIONS"\n', { mode: 0o755 });
  const { default: dns } = await import('node:dns/promises');
  const { makePacketMonitorRouter } = await load('routes/packet-monitor.ts');
  const out = [];
  for (const { dir, names, connections, paths } of input.packets) {
    dns.reverse = async (address) => { if (!(address in names)) throw new Error('ENOTFOUND'); return [names[address], '2 つ目']; };
    syncBuiltinESMExports();
    process.env.FAKE_CONNECTIONS = `${dir}.json`;
    process.env.MEMORIA_PACKETMON_LOG_ROOT = dir;
    writeFileSync(process.env.FAKE_CONNECTIONS, JSON.stringify(connections));
    const router = makePacketMonitorRouter();
    out.push(await Promise.all(paths.map(async (path) => {
      const { generated_at, log_root, ...answer } = await (await router.request(`/api/packet-monitor/${path}`)).json();
      return answer;
    })));
  }
  return out;
})();
const background = input.background && await runBackground(input.background);
const out = { runs, texts, photos, shops, forms, checks, patterns, pages, rails, walks, books, packets, background, ...(input.queue ? { queue: await runQueue(input.queue) } : {}) };
await Promise.allSettled(sent); // Concordia への転送は待たれないので、終わる前に出し切る
process.stdout.write(`${JSON.stringify(out)}\n`, () => process.exit(0));
