// 端末の OwnTracks の代わり: mqtt.js (Node 版の依存) と、あれば mosquitto_pub と、生のソケット
import { execFile } from 'node:child_process';
import { once } from 'node:events';
import { createRequire } from 'node:module';
import { connect as connectTcp } from 'node:net';
import { join } from 'node:path';
import { promisify } from 'node:util';

const QUIET_MS = 400;
const run = promisify(execFile);
const packageOf = (serverDir, name) => createRequire(join(serverDir, 'package.json'))(name);

/** つなげたら client、断られたら { code } を返す。 */
export async function openPhone(serverDir, port, options = {}) {
  const client = packageOf(serverDir, 'mqtt').connect({ host: '127.0.0.1', port, protocol: 'mqtt', reconnectPeriod: 0, connectTimeout: 5_000, ...options });
  return new Promise((resolve) => {
    client.once('connect', () => resolve(client));
    client.once('error', (error) => { client.end(true); resolve({ code: error.code ?? error.message }); });
  });
}

export const startOutsideBroker = async (serverDir, authenticate) => {
  const { Aedes } = await import(createRequire(join(serverDir, 'package.json')).resolve('aedes'));
  const { createServer } = await import('node:net');
  const broker = await Aedes.createBroker({ authenticate });
  const server = createServer(broker.handle);
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return { broker, port: server.address().port, stop: () => new Promise((resolve) => { broker.close(() => server.close(resolve)); }) };
};

/** 終了コードを返す。道具が無ければ null。 */
export const mosquittoPub = (port, ...args) => run('mosquitto_pub', ['-h', '127.0.0.1', '-p', String(port), ...args]).then(() => 0, (error) => (error.code === 'ENOENT' ? null : error.code));

/** 書いたとおりのバイト列を送り、返ってきたものと、切られたかを返す。 */
export async function sendRaw(port, bytes) {
  const socket = connectTcp(port, '127.0.0.1');
  await once(socket, 'connect');
  const chunks = [];
  let isClosed = false;
  socket.on('data', (chunk) => chunks.push(chunk));
  socket.on('error', () => {});
  socket.on('close', () => { isClosed = true; });
  socket.write(bytes);
  await new Promise((resolve) => setTimeout(resolve, QUIET_MS));
  socket.destroy();
  return `${Buffer.concat(chunks).toString('hex')}${isClosed ? ' 切られた' : ''}`;
}
