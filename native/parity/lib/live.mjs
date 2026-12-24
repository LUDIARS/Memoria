// /ws/locations を両方の本体に繋いで、切り替えの応答と、届いた文を比べる。
import { once } from 'node:events';
import { request } from 'node:http';
import { isDeepStrictEqual } from 'node:util';

import { maskNow } from './compare.mjs';

const SETTLE_MS = 300; // 応答より後に届く文を待つ長さ
const HANDSHAKE = { connection: 'Upgrade', upgrade: 'websocket', 'sec-websocket-version': '13', 'sec-websocket-key': 'dGhlIHNhbXBsZSBub25jZQ==' };

/** 切り替えの応答の状態と見出し */
export function handshake(port, { path, headers = {} }) {
  return new Promise((resolve) => {
    const req = request({ host: '127.0.0.1', port, path, headers: { ...HANDSHAKE, ...headers }, agent: false });
    req.on('upgrade', (res, socket) => {
      socket.destroy();
      const kept = Object.entries(res.headers).filter(([name]) => name !== 'x-request-id').map(([name, value]) => [name, value.toLowerCase()]);
      resolve({ status: res.statusCode, headers: Object.fromEntries(kept.sort(([a], [b]) => (a < b ? -1 : 1))) });
    });
    req.on('response', (res) => { res.resume(); resolve({ status: res.statusCode }); });
    req.on('error', () => resolve({ status: 'closed' }));
    req.end();
  });
}

/** 届いた文を、group(文) ごとに溜める */
async function listen(port, path, group) {
  const socket = new WebSocket(`ws://127.0.0.1:${port}${path}`);
  const received = [];
  socket.addEventListener('message', ({ data }) => received.push({ group: group(JSON.parse(data)), text: maskNow(data).replace(/"ts":\d{13}/, '"ts":<now>') }));
  await once(socket, 'open');
  return { texts: () => Object.values(Object.groupBy(received.filter((message) => message.group !== null), (message) => message.group)).flat().map((message) => message.text), close: () => socket.close() };
}

/** group(文) が同じ文どうしで順番を比べる (裏の処理が流す文は、ほかの文との前後が決まらない)。group が null を返した文は比べない */
export function watchLive({ path, handshakes = [], group = () => '' }) {
  return async (ports) => {
    const problems = [];
    for (const item of handshakes) {
      if (item.refused) { // C++ 版だけが断る
        const { status } = await handshake(ports[1], item);
        if (status !== 403) problems.push(`WebSocket の切り替えを断らない ${JSON.stringify(item)}: ${status}`);
        continue;
      }
      const [expected, actual] = await Promise.all(ports.map((port) => handshake(port, item)));
      if (!isDeepStrictEqual(expected, actual)) problems.push(`WebSocket の切り替え ${JSON.stringify(item)}: Node ${JSON.stringify(expected)} / C++ ${JSON.stringify(actual)}`);
    }
    const clients = await Promise.all(ports.map((port) => listen(port, path, group)));
    return {
      async finish() {
        await new Promise((resolve) => setTimeout(resolve, SETTLE_MS));
        const [expected, actual] = clients.map((client) => client.texts());
        for (const client of clients) client.close();
        const at = Array.from({ length: Math.max(expected.length, actual.length) }).findIndex((_, i) => expected[i] !== actual[i]);
        if (at >= 0) problems.push(`WebSocket の ${at + 1} 通目 (Node ${expected.length} 通、C++ ${actual.length} 通)\n--- Node\n${expected[at]}\n--- C++\n${actual[at]}`);
        return problems;
      },
    };
  };
}
