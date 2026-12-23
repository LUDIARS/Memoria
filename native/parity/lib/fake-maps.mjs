// Google の地図と HeartRails の代わり。どちらの本体からも、同じ要求が 1 回ずつ届くはず
import { once } from 'node:events';
import { createServer } from 'node:http';

const HEADERS = ['content-type', 'x-goog-api-key', 'x-goog-fieldmask'];

/** answer({ path, query, body }) は、JSON にする値か、{ status, text }。undefined なら返事をしない */
export async function startMaps(answer) {
  const received = [];
  const server = createServer(async (req, res) => {
    const chunks = [];
    for await (const chunk of req) chunks.push(chunk);
    const body = Buffer.concat(chunks).toString();
    received.push(JSON.stringify([req.method, req.url, HEADERS.map((name) => req.headers[name] ?? null), body]));
    const url = new URL(req.url, 'http://maps.test');
    const reply = answer({ path: url.pathname, query: url.searchParams, body: body && JSON.parse(body) });
    if (reply === undefined) return;
    const { status = 200, text = JSON.stringify(reply), headers = {} } = reply?.text === undefined ? {} : reply;
    res.writeHead(status, { 'content-type': 'application/json', ...headers });
    res.end(text);
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  const base = `http://127.0.0.1:${server.address().port}`;
  return {
    env: {
      MEMORIA_GOOGLE_PLACES_BASE: `${base}/places`, MEMORIA_GOOGLE_MAPS_BASE: `${base}/maps`, MEMORIA_GOOGLE_GEOLOCATION_BASE: `${base}/geolocation`, MEMORIA_HEARTRAILS_BASE: `${base}/heartrails`,
    },
    count: () => received.length,
    check: () => [...new Set(received)].map((key) => [key, received.filter((other) => other === key).length]).filter(([, count]) => count % 2 !== 0).map(([key, count]) => `${key} が ${count} 回`),
    stop: () => new Promise((resolve) => { server.close(resolve); server.closeAllConnections(); }),
  };
}
