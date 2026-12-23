// Tendentia の要点: 偽の相手の応答から写す項目と、つながらないときの理由
import { createServer } from 'node:http';
import { once } from 'node:events';

const highlight = (more) => ({ title: ' 題名 ', url: 'https://A.test/x y?q=日本', sourceName: ' 出所 ', rank: 2.5, reasons: ['a', 5, 'b', 'c', 'd'], extra: '写さない', ...more });
const OVERVIEW = {
  lastCrawledAt: '2026-01-02', secret: 'x',
  crossHits: [{ title: '話題', sources: [{ name: ' A ' }, { name: '' }, null, 'x', { name: 5 }, { name: 'B' }] }, { title: ' ' }, null, 'x', { title: '長'.repeat(400), sources: 'x' }, ...Array.from({ length: 10 }, (_, index) => ({ title: `他 ${index}` }))],
  genres: [
    { genre: 'tech', label: '技術', highlights: [highlight(), highlight({ url: 'ftp://x' }), highlight({ url: 'x' }), highlight({ url: null, rank: '1', reasons: 'x', sourceName: null }), highlight({ title: 5 }), highlight({ title: '' }), null, 'x', []] },
    { genre: 'empty', highlights: [] }, { genre: ' ', highlights: [highlight()] }, { genre: 'no-label', highlights: [highlight({ rank: -1e300 })] }, { genre: 'odd', highlights: {} }, null, 5,
  ],
};
const ANSWER = JSON.stringify({ overview: OVERVIEW });
const CASES = { ok: { overview: OVERVIEW }, minimal: { overview: {} }, odd: { overview: { lastCrawledAt: 5, crossHits: {}, genres: 'x' } }, missing: {}, 'null-overview': { overview: null }, list: { overview: [] }, null: null };

const request = (more = {}) => ({ path: '/api/tendentia/summary', ...more });
const scenario = (name, { status = 200, body, requests = [request()], env = (base) => ({ TENDENTIA_URL: base }) }) => ({
  name,
  setup: async () => {
    const calls = [];
    const server = createServer((req, res) => {
      calls.push(req.url);
      res.writeHead(status, { 'content-type': 'application/json', ...(status === 302 && { location: '/x' }) }).end(body);
    });
    server.listen(0, '127.0.0.1');
    await once(server, 'listening');
    return {
      requests, env: env(`http://127.0.0.1:${server.address().port}`), stop: async () => { server.closeAllConnections(); server.close(); },
      check: () => (calls.length % 2 === 0 && calls.every((url) => url === '/api/trend-crawler/overview') ? [] : [JSON.stringify(calls)]),
    };
  },
});
// 通信に失敗した理由と、JSON が読めなかった理由の文は、部品の違いで変わる
const vague = { rewrite: (body) => body.replace(/接続できません \([^)]*\)/, '接続できません (<理由>)') };

export const setup = scenario('', { body: ANSWER, requests: [request(), request({ headers: { origin: 'https://evil.test' } })] }).setup;
export const variants = [
  ...Object.entries(CASES).map(([name, body]) => scenario(name, { body: JSON.stringify(body) })),
  scenario('public-url', { body: ANSWER, env: (base) => ({ TENDENTIA_URL: `${base}/path?x`, TENDENTIA_PUBLIC_URL: 'HTTPS://T.test:443/x' }) }), scenario('fails', { status: 503, body: 'x' }), scenario('broken', { body: '<html>', requests: [request(vague)] }),
  scenario('unreachable', { env: () => ({ TENDENTIA_URL: 'http://127.0.0.1:9' }), requests: [request(vague)] }), ...Object.entries({ none: {}, 'odd-url': { TENDENTIA_URL: 'x', TENDENTIA_PUBLIC_URL: 'ftp://x' }, 'only-public': { TENDENTIA_PUBLIC_URL: 'https://t.test' } }).map(([name, env]) => scenario(name, { env: () => env })),
];
