// Node 版と C++ 版の本体を、作業用の data ディレクトリで起動して止める。外への接続はできるだけ切っておく。
import { spawn } from 'node:child_process';
import { once } from 'node:events';
import { createServer } from 'node:net';
import { join } from 'node:path';

const READY_TIMEOUT_MS = 60_000;
const mapsShim = new URL('../fixtures/maps-shim.mjs', import.meta.url).href;
// 場所の名前と駅の一覧は、どの領域でも起動して数秒で聞きに行く。偽の相手 (fake-maps.mjs) を立てない領域では、誰も待っていない所へ向ける
const NOWHERE = 'http://127.0.0.1:9';
const NO_MAPS = { MEMORIA_GOOGLE_PLACES_BASE: NOWHERE, MEMORIA_GOOGLE_MAPS_BASE: NOWHERE, MEMORIA_GOOGLE_GEOLOCATION_BASE: NOWHERE, MEMORIA_HEARTRAILS_BASE: NOWHERE };

export async function freePort() {
  const probe = createServer();
  probe.listen(0, '127.0.0.1');
  await once(probe, 'listening');
  const { port } = probe.address();
  probe.close();
  await once(probe, 'close');
  return port;
}

/** 応答が返るまで待つ。プロセスが先に終わったら、その出力を付けて失敗させる。 */
export async function waitReady(url, child, readLog) {
  const deadline = Date.now() + READY_TIMEOUT_MS;
  while (Date.now() < deadline) {
    if (child.exitCode !== null || child.signalCode !== null) break;
    const ok = await fetch(url).then((res) => res.ok, () => false);
    if (ok) return;
    await new Promise((resolve) => setTimeout(resolve, 100));
  }
  throw new Error(`server did not become ready: ${url}\n${readLog()}`);
}

export async function stop(child) {
  if (child.pid === undefined || child.exitCode !== null || child.signalCode !== null) return;
  const exited = once(child, 'exit');
  child.kill('SIGTERM');
  const timer = setTimeout(() => child.kill('SIGKILL'), 5_000);
  await exited;
  clearTimeout(timer);
}

async function start(command, args, { serverDir, dataDir, env = {} }) {
  const port = await freePort();
  const child = spawn(command, args, {
    cwd: serverDir,
    env: {
      PATH: process.env.PATH, HOME: process.env.HOME, LANG: 'C.UTF-8', TZ: 'Asia/Tokyo',
      MEMORIA_PORT: String(port), MEMORIA_DATA: dataDir, MEMORIA_MQTT_BROKER: 'off', MEMORIA_RAG: '0', ...NO_MAPS,
      ...env,
    },
    stdio: ['ignore', 'pipe', 'pipe'],
  });
  let log = '';
  for (const stream of [child.stdout, child.stderr]) stream.on('data', (chunk) => { log += chunk; });
  const failed = new Promise((_, reject) => child.once('error', reject));
  try {
    await Promise.race([waitReady(`http://127.0.0.1:${port}/api/health`, child, () => log), failed]);
  } catch (error) {
    await stop(child);
    throw error;
  }
  return { port, base: `http://127.0.0.1:${port}`, log: () => log, stop: () => stop(child), dbPath: join(dataDir, 'memoria.db') };
}

// tsx の CLI は node をもう 1 つ起こすので、止めやすいように --import で同じプロセスに載せる
export const startNodeServer = (options) => start(process.execPath, ['--import', 'tsx', '--import', mapsShim, 'index.js'], options);
export const startNativeServer = (binary, options) => start(binary, [], options);
