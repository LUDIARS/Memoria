// 偽の OpenAI 互換サーバ (手元の LLM の代わり) と、偽の Concordia
import { once } from 'node:events';
import { createServer } from 'node:http';
import { text } from 'node:stream/consumers';
import { fileURLToPath } from 'node:url';

/** 「この返事をして」という印。偽のページの中やアプリの窓の題名に置くと、依頼文に混ざって scripted へ届く。いくつかあれば最後のものが効く。 */
export const replyMark = (reply) => `REPLY[${Buffer.from(typeof reply === 'string' ? reply : JSON.stringify(reply)).toString('base64')}]`;
export const markedReply = (prompt, unmarked = '') => Buffer.from([...prompt.matchAll(/REPLY\[([A-Za-z0-9+/=]*)\]/g)].at(-1)?.[1] ?? Buffer.from(unmarked).toString('base64'), 'base64').toString();

/**
 * パスの頭で振る舞いを選べる。届いたものは calls に残す。
 * Node 版と C++ 版が同じ相手を使うときは、同じ要求が偶数個ずつ届くはずなので、unpaired で合わないものを見る。
 * unmarked は、印の無い依頼への返事。
 * replyTo(依頼文) は、/custom で始まる番地への返事を決める。mask は、比べる前に、届いた本文の毎回変わる所を伏せる。
 */
export async function startFakeApi({ replyTo = () => '', unmarked = '', mask = (body) => body } = {}) {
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
    custom: (body) => [200, reply(replyTo(JSON.parse(body).messages.at(-1).content))],
    scripted: (body) => [200, reply(markedReply(JSON.parse(body).messages.at(-1).content, unmarked))],
  };
  const server = createServer(async (req, res) => {
    const body = await text(req);
    const headers = Object.fromEntries(['content-type', 'authorization'].map((name) => [name, req.headers[name]]));
    calls.push({ method: req.method, path: req.url, headers, body: body.replace(/duration=\d+ms/g, 'duration=<ms>') });
    if (req.url.startsWith('/hangs/')) return;
    const [status, answer] = (scenes[req.url.split('/')[1]] ?? scenes.ok)(body);
    res.writeHead(status, { 'content-type': 'application/json' }).end(answer);
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  const unpaired = () => {
    const counts = new Map();
    for (const { path, body } of calls) { const key = path + mask(body); counts.set(key, (counts.get(key) ?? 0) + 1); };
    return [...counts].filter(([, count]) => count % 2 !== 0).map(([key, count]) => `${key.slice(0, 1500)} が ${count} 回`);
  };
  return { calls, unpaired, base: `http://127.0.0.1:${server.address().port}`, close: () => { server.closeAllConnections(); server.close(); } };
}

/** 引数と依頼文をそのまま返す、偽の claude を使わせる設定。 */
export const ECHO_CLAUDE = { 'llm.bin.claude': fileURLToPath(new URL('../fixtures/bin/echo-llm.mjs', import.meta.url)) };
export const NO_CLAUDE = { 'llm.bin.claude': '/nonexistent/claude' };

export function saveSettings(db, settings) {
  const insert = db.prepare('INSERT INTO app_settings (key, value) VALUES (?, ?)');
  for (const entry of Object.entries(settings)) insert.run(...entry);
}
