// Node 版と C++ 版の本体を、作業用の data ディレクトリで起動して止める。外への接続はできるだけ切っておく。
import { spawn } from 'node:child_process';
import { randomInt } from 'node:crypto';
import { once } from 'node:events';
import { createServer } from 'node:net';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

const READY_TIMEOUT_MS = 60_000;
const mapsShim = new URL('../fixtures/maps-shim.mjs', import.meta.url).href;
const githubShim = new URL('../fixtures/github-shim.mjs', import.meta.url).href;
const discordShim = new URL('../fixtures/discord-shim.mjs', import.meta.url).href;
const booksShim = new URL('../fixtures/books-shim.mjs', import.meta.url).href;
const pushShim = new URL('../fixtures/push-shim.mjs', import.meta.url).href;
// 場所の名前と駅の一覧は、どの領域でも起動して数秒で聞きに行く。偽の相手 (fake-maps.mjs) を立てない領域では、誰も待っていない所へ向ける
const NOWHERE = 'http://127.0.0.1:9';
const NO_MAPS = { MEMORIA_GOOGLE_PLACES_BASE: NOWHERE, MEMORIA_GOOGLE_MAPS_BASE: NOWHERE, MEMORIA_GOOGLE_GEOLOCATION_BASE: NOWHERE, MEMORIA_HEARTRAILS_BASE: NOWHERE };
// 利用者へ届くもの (WebPush・LINE・Discord) も、本物へは決して送らない
const NO_MESSAGES = { MEMORIA_PUSH_SERVICE_BASE: NOWHERE, MEMORIA_LINE_API_BASE: NOWHERE, MEMORIA_DISCORD_API_BASE: NOWHERE };
// 雨の知らせは起動の 15 秒後に予報を聞きに行く。偽の相手は fake-weather.mjs
const NO_WEATHER = { MEMORIA_OPEN_METEO_BASE: NOWHERE, MEMORIA_METNO_BASE: NOWHERE, MEMORIA_OPENWEATHERMAP_BASE: NOWHERE, MEMORIA_WEATHERAPI_BASE: NOWHERE };
// ブリーフィングの材料と、起動してすぐに取りに行く運行情報。偽の相手は fake-open-data.mjs
const NO_OPEN_DATA = { MEMORIA_TRAIN_DELAY_BASE: NOWHERE, MEMORIA_AIR_QUALITY_BASE: NOWHERE, MEMORIA_P2PQUAKE_BASE: NOWHERE, MEMORIA_JMA_BASE: NOWHERE, MEMORIA_YAHOO_TRANSIT_BASE: NOWHERE };
// 開発量 (dev-throughput) は、どの領域でも起動してすぐ GitHub へ聞きに行く。鍵も、この PC の gh の本物は使わせない
const NO_GITHUB = { MEMORIA_GITHUB_API_BASE: NOWHERE };
export const FAKE_GH = fileURLToPath(new URL('../fixtures/gh-bin', import.meta.url));
// 本の巡回は起動の 1 分後に、週に 1 度の分がまだなら動く
const NO_BOOKS = { MEMORIA_GOOGLE_BOOKS_BASE: NOWHERE, MEMORIA_NDL_SEARCH_BASE: NOWHERE, MEMORIA_OPENBD_BASE: NOWHERE, MEMORIA_RAKUTEN_BOOKS_BASE: NOWHERE };

// OS が外向きの接続に使う番号 (Linux は 32768 から) を避ける。避けないと、調べてから本体が使うまでの間に取られることがある
const FIRST_PORT = 20_000;
const LAST_PORT = 32_000;

export async function freePort() {
  for (;;) {
    const port = randomInt(FIRST_PORT, LAST_PORT);
    const probe = createServer();
    const isFree = await new Promise((resolve) => {
      probe.once('error', () => resolve(false));
      probe.listen(port, '0.0.0.0', () => resolve(true));
    });
    if (!isFree) continue;
    probe.close();
    await once(probe, 'close');
    return port;
  }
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
  // 内蔵の MQTT broker はふだん止めておき、env で 'on' にした領域でだけ、別々の番号で待たせる
  const mqttPort = env.MEMORIA_MQTT_BROKER === 'on' ? await freePort() : null;
  const child = spawn(command, args, {
    cwd: serverDir,
    env: {
      HOME: process.env.HOME, LANG: 'C.UTF-8', TZ: 'Asia/Tokyo',
      MEMORIA_PORT: String(port), MEMORIA_DATA: dataDir, MEMORIA_MQTT_BROKER: 'off', MEMORIA_RAG: '0', ...NO_MAPS, ...NO_WEATHER, ...NO_BOOKS, ...NO_MESSAGES, ...NO_GITHUB, ...NO_OPEN_DATA,
      ...env, PATH: `${FAKE_GH}:${env.PATH ?? process.env.PATH}`, ...mqttPort && { MEMORIA_MQTT_BROKER_HOST: '127.0.0.1', MEMORIA_MQTT_BROKER_PORT: String(mqttPort) },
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
  return { port, mqttPort, base: `http://127.0.0.1:${port}`, log: () => log, stop: () => stop(child), dbPath: join(dataDir, 'memoria.db') };
}

// tsx の CLI は node をもう 1 つ起こすので、止めやすいように --import で同じプロセスに載せる
export const startNodeServer = (options) => start(process.execPath, ['--import', 'tsx', '--import', mapsShim, '--import', booksShim, '--import', pushShim, '--import', githubShim, '--import', discordShim, 'index.js'], options);
export const startNativeServer = (binary, options) => start(binary, [], options);
