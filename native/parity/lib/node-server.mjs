// Node 版の本体を、作業用の data ディレクトリで起動して止める。外への接続はできるだけ切っておく。
import { spawn } from 'node:child_process';
import { once } from 'node:events';
import { createServer } from 'node:net';
import { join } from 'node:path';

const READY_TIMEOUT_MS = 60_000;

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
  if (child.exitCode !== null || child.signalCode !== null) return;
  const exited = once(child, 'exit');
  child.kill('SIGTERM');
  const timer = setTimeout(() => child.kill('SIGKILL'), 5_000);
  await exited;
  clearTimeout(timer);
}

export async function startNodeServer({ serverDir, dataDir, env = {} }) {
  const port = await freePort();
  // tsx の CLI は node をもう 1 つ起こすので、止めやすいように --import で同じプロセスに載せる
  const child = spawn(process.execPath, ['--import', 'tsx', 'index.js'], {
    cwd: serverDir,
    env: {
      PATH: process.env.PATH, HOME: process.env.HOME, LANG: 'C.UTF-8', TZ: 'Asia/Tokyo',
      MEMORIA_PORT: String(port), MEMORIA_DATA: dataDir, MEMORIA_MQTT_BROKER: 'off', MEMORIA_RAG: '0',
      ...env,
    },
    stdio: ['ignore', 'pipe', 'pipe'],
  });
  let log = '';
  for (const stream of [child.stdout, child.stderr]) stream.on('data', (chunk) => { log += chunk; });
  const base = `http://127.0.0.1:${port}`;
  try {
    await waitReady(`${base}/api/health`, child, () => log);
  } catch (error) {
    await stop(child);
    throw error;
  }
  return { base, log: () => log, stop: () => stop(child), dbPath: join(dataDir, 'memoria.db') };
}
