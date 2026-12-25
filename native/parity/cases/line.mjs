// LINE へ送る設定と試し送り。届く要求は偽の LINE で比べる
import { once } from 'node:events';
import { createServer } from 'node:http';

const id = (digit, kind = 'U') => kind + digit.repeat(32);
const ANSWERS = { 1: [200, '{}'], 2: [400, `{"message":"${'だめ😀'.repeat(100)}"}`], 3: [500, ''], 4: [401, ' 空白つき \n'] };

/** 偽の LINE。返事は送り先の ID の 2 文字目で決まる */
export async function startLine() {
  const received = [];
  const server = createServer(async (req, res) => {
    const chunks = [];
    for await (const chunk of req) chunks.push(chunk);
    const body = Buffer.concat(chunks).toString();
    received.push(JSON.stringify([req.method, req.url, req.headers.authorization, req.headers['content-type'], body]));
    const answer = ANSWERS[JSON.parse(body).to[1]];
    if (!answer) { req.socket.destroy(); return; }
    res.writeHead(answer[0]);
    res.end(answer[1]);
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return {
    env: { MEMORIA_LINE_API_BASE: `http://127.0.0.1:${server.address().port}` },
    /** pushes は、片方の本体から届くはずの数 (省ける) */
    check: (pushes) => [
      ...[...new Set(received)].filter((key) => received.filter((other) => other === key).length % 2 !== 0).map((key) => `LINE: 片方にだけ届いた: ${key}`),
      ...pushes === undefined || received.length === pushes * 2 ? [] : [`LINE: ${pushes} 通ずつのはずが、合わせて ${received.length} 通: ${received.join('\n')}`],
    ],
    stop: () => new Promise((resolve) => { server.close(resolve); server.closeAllConnections(); }),
  };
}

// 断った理由は、C++ 版では error にも入る。つながらないとき (C++ 版だけが 502 と理由で答える) は tests/request_values_test.cpp で見る
const intended = ({ ok, ...rest }) => (ok === false ? { ok, error: rest.reason, ...rest } : { ok, ...rest });
const put = (body, more = {}) => ({ method: 'PUT', path: '/api/line/settings', body, intended, ...more });
const read = { path: '/api/line/settings' };
const test = { method: 'POST', path: '/api/line/test', body: {}, intended };

export const setup = async () => ({
  ...await startLine(),
  requests: [
    read, test, put({ token: ' 架空の鍵 ' }, { note: 'ASCII でない鍵' }), put({ token: ' dummy-token ' }), test, read,
    ...[{ to: 'x' }, { to: id('A') }, { to: `${id('1')}\n` }, { to: id('1', 'X') }, { to: `${id('1')}1` }, { token: 'other', to: 'x' }, { to: 5, token: 5 }, 'null', '[]', '壊れた', {}].flatMap((body) => [put(body), read]),
    ...['1', '2', '3', '4'].flatMap((digit) => [put({ to: ` ${id(digit, 'UCR'[digit % 3])} ` }), test]),
    put({ to: '' }), test, put({ clearToken: 'true' }), read, put({ clearToken: true, token: 'x', to: id('1') }), read, test,
    { ...test, body: undefined }, put('{}', { headers: { 'content-type': 'text/plain' } }), { ...read, headers: { origin: 'https://evil.test' } }, { ...read, headers: { 'x-forwarded-for': '10.0.0.1' } },
  ],
});
