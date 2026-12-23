// 見比べの道具の Node 側 (C++ 側は native/parity/probe/main.cpp)。server/ を作業ディレクトリにして tsx の上で動かす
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

const out = { runs, ...(input.queue ? { queue: await runQueue(input.queue) } : {}) };
await Promise.allSettled(sent); // Concordia への転送は待たれないので、終わる前に出し切る
process.stdout.write(`${JSON.stringify(out)}\n`, () => process.exit(0));
