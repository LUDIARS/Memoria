// 偽の Actio。タスクを覚えていて、届いた要求を順に残す。両方の本体が書き込むので、1 つずつ立てて (startActioPair)、届いた要求の並びを比べる
import { once } from 'node:events';
import { createServer } from 'node:http';
import { text } from 'node:stream/consumers';
import { isDeepStrictEqual } from 'node:util';

const COMPARED_HEADERS = ['accept', 'content-type', 'authorization'];
const STATUS_GROUPS = { todo: ['open'], doing: ['in_progress', 'blocked'], done: ['done', 'cancelled'] };
const TO_ACTIO = { todo: 'open', doing: 'in_progress', done: 'done' };

/** Actio が返す形のタスク。 */
export const actioTask = (id, more = {}) => ({
  id, title: `タスク ${id}`, description: null, status: 'open', kind: 'task', creatorType: 'human', category: null, deadline: null,
  createdAt: '2026-01-01T00:00:00.000Z', updatedAt: '2026-01-02T00:00:00.000Z', pluginId: null, pluginRef: null, pluginPayload: null, ...more,
});

/** answer(要求) が [状態, 本文, 見出し] を返せば、覚えているタスクより先にそれを使う。 */
export async function startActio({ tasks = [], categories = ['学習', 'a/b %'], answer = () => null } = {}) {
  const stored = new Map(tasks.map((task) => [task?.id, structuredClone(task)]));
  const names = [...categories];
  const calls = [];
  let created = 0;
  const change = (task, body) => {
    for (const [from, to] of [['title', 'title'], ['details', 'description'], ['kind', 'kind'], ['creator_type', 'creatorType'], ['due_at', 'deadline'], ['category', 'category']]) if (from in body) task[to] = body[from];
    if ('status' in body) task.status = TO_ACTIO[body.status];
    return task;
  };
  const handle = (method, url, body) => {
    const [, , , id, name] = url.pathname.split('/').map(decodeURIComponent);
    if (id === 'categories') {
      if (method === 'POST') names.push(body.name);
      if (method === 'DELETE') names.splice(0, names.length, ...names.filter((known) => known !== name));
      return [200, { items: names }];
    }
    if (!id && method === 'GET') {
      const [kind, status] = [url.searchParams.get('kind'), url.searchParams.get('status')];
      return [200, { tasks: [...stored.values()].filter((task) => (kind === 'all' || !task?.kind || task.kind === kind) && (!status || STATUS_GROUPS[status].includes(task.status))), nextCursor: null }];
    }
    if (!id) {
      created += 1;
      const task = change(actioTask(`new-${created}`, { createdAt: `2026-02-0${created}T00:00:00.000Z` }), body);
      stored.set(task.id, task);
      return [201, { task }];
    }
    if (!stored.has(id)) return [404, { error: 'Not found' }];
    if (method === 'DELETE') { stored.delete(id); return [200, { ok: true }]; }
    return [200, { task: method === 'PATCH' ? change(stored.get(id), body) : stored.get(id) }];
  };
  const server = createServer(async (req, res) => {
    const raw = await text(req);
    calls.push({ method: req.method, path: req.url, headers: Object.fromEntries(COMPARED_HEADERS.map((name) => [name, req.headers[name]])), body: raw.replace(/request:[0-9a-f-]{36}/, 'request:<uuid>') });
    const [status, body, headers] = answer({ method: req.method, path: req.url }) ?? handle(req.method, new URL(req.url, 'http://actio.test'), raw ? JSON.parse(raw) : {});
    res.writeHead(status, { 'content-type': 'application/json', ...headers }).end(typeof body === 'string' ? body : JSON.stringify(body));
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return { calls, base: `http://127.0.0.1:${server.address().port}`, stop: () => new Promise((resolve) => { server.close(resolve); server.closeAllConnections(); }) };
}

/** C++ 版は、一覧を 500 件ずつ、本文も付けて、最後のページまで読む。Node 版は最初の 100 件だけ */
export const withoutPaging = (path) => path?.replace('&limit=500&include=description', '');

/** Node 版は、作ったり変えたりした直後に同じものを読み直す。C++ 版は、そのときの返事を使う */
const isRereading = (call) => call?.method === 'GET' && /^\/api\/tasks\/new-\d+$/.test(call.path);

/** 届いた要求の並びが違う所の文。 */
export function callDifferences(...sent) {
  const [expected, actual] = sent.map((calls) => calls.filter((call) => !isRereading(call)).map((call) => ({ ...call, path: withoutPaging(call.path) })));
  const problems = [];
  for (let i = 0; i < Math.max(expected.length, actual.length); i += 1) {
    if (!isDeepStrictEqual(expected[i], actual[i])) problems.push(`${i + 1} 番目の要求が違う\n  Node: ${JSON.stringify(expected[i])}\n  C++ : ${JSON.stringify(actual[i])}`);
  }
  return problems.slice(0, 5);
}

/** 両方の本体に 1 つずつ立てる。setup の戻り値として使える形。env は両方に足すもの。 */
export async function startActioPair(options, env = {}) {
  const pair = [await startActio(options), await startActio(options)];
  return {
    pair, env,
    envs: pair.map(({ base }) => ({ ACTIO_URL: base })),
    check: () => callDifferences(...pair.map(({ calls }) => calls)),
    stop: async () => { await Promise.all(pair.map((actio) => actio.stop())); },
  };
}
