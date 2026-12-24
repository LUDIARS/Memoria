// この PC の Chrome を 1 つ起こし、Chrome DevTools Protocol (CDP) を WebSocket で直に話す。npm の部品は要らない (Node 22 から WebSocket が入っている)
import { spawn, spawnSync } from 'node:child_process';
import { mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';

const START_MS = 30_000;
const ANSWER_MS = 30_000;
const KILL_MS = 5_000;
const NAMES = ['google-chrome', 'google-chrome-stable', 'chromium', 'chromium-browser'];

/** MEMORIA_CHROME か、PATH にある Chrome。無ければ null */
export function findChrome() {
  if (process.env.MEMORIA_CHROME) return process.env.MEMORIA_CHROME;
  return NAMES.find((name) => spawnSync(name, ['--version'], { stdio: 'ignore' }).status === 0) ?? null;
}

const optionsFor = (profile) => [
  '--headless=new', '--remote-debugging-port=0', '--remote-allow-origins=*', `--user-data-dir=${profile}`,
  '--no-sandbox',		// 開くのは、この場で起こした本体の作り物の画面だけ。CI の決まりで sandbox を作れず、起きないことがある
  '--no-first-run', '--no-default-browser-check', '--disable-dev-shm-usage', '--mute-audio', '--hide-scrollbars', '--lang=ja',
  '--disable-extensions', '--disable-sync', '--disable-default-apps', '--disable-component-update', '--disable-background-networking',
  '--disable-background-timer-throttling', '--disable-backgrounding-occluded-windows', '--disable-renderer-backgrounding',
  // 画面からの要求は browser-page.mjs が 1 つずつ止める。Chrome 自身の分も、外の名前を引けなくして止める
  '--host-resolver-rules=MAP * ~NOTFOUND , EXCLUDE localhost , EXCLUDE 127.0.0.1',
  'about:blank',
];

function waitAddress(child) {
  return new Promise((done, fail) => {
    let log = '';
    const timer = setTimeout(() => fail(new Error(`Chrome が起きません\n${log.slice(-2000)}`)), START_MS);
    child.stderr.on('data', (chunk) => {
      log += chunk;
      const address = /DevTools listening on (ws:\/\/\S+)/.exec(log)?.[1];
      if (!address) return;
      clearTimeout(timer);
      done(address);
    });
    child.once('error', fail);
    child.once('exit', (code) => {
      clearTimeout(timer);
      fail(new Error(`Chrome が終わりました (${code})\n${log.slice(-2000)}`));
    });
  });
}

/** CDP の 1 本の接続。命令に番号を付けて送り、答えと知らせを分ける */
export class Connection {
  #socket;
  #nextId = 1;
  #waiting = new Map();
  #listeners = new Map();

  static async open(address) {
    const socket = new WebSocket(address);
    await new Promise((done, fail) => {
      socket.addEventListener('open', done, { once: true });
      socket.addEventListener('error', () => fail(new Error(`Chrome につながりません: ${address}`)), { once: true });
    });
    return new Connection(socket);
  }

  constructor(socket) {
    this.#socket = socket;
    socket.addEventListener('message', ({ data }) => this.#receive(JSON.parse(data)));
    socket.addEventListener('close', () => {
      for (const { fail, method } of this.#waiting.values()) fail(new Error(`${method}: Chrome との接続が切れました`));
      this.#waiting.clear();
    });
  }

  send(method, params = {}, sessionId = undefined) {
    if (this.#socket.readyState !== WebSocket.OPEN) return Promise.reject(new Error(`${method}: Chrome との接続が切れています`));
    const id = this.#nextId++;
    return new Promise((done, fail) => {
      const timer = setTimeout(() => this.#settle(id)?.fail(new Error(`${method}: ${ANSWER_MS / 1000} 秒待っても答えがありません`)), ANSWER_MS);
      this.#waiting.set(id, { method, done, fail, timer });
      this.#socket.send(JSON.stringify({ id, method, params, ...sessionId && { sessionId } }));
    });
  }

  /** sessionId のページの知らせを run(名前, 中身) で受ける */
  listen(sessionId, run) {
    this.#listeners.set(sessionId, run);
  }

  close() {
    this.#socket.close();
  }

  #settle(id) {
    const waiting = this.#waiting.get(id);
    this.#waiting.delete(id);
    clearTimeout(waiting?.timer);
    return waiting;
  }

  #receive({ id, method, params, result, error, sessionId }) {
    if (id === undefined) {
      this.#listeners.get(sessionId)?.(method, params);
      return;
    }
    const waiting = this.#settle(id);
    if (error) waiting?.fail(new Error(`${waiting.method}: ${error.message}`));
    else waiting?.done(result);
  }
}

/** Chrome を起こす。記録 (クッキー・Service Worker など) は、使い捨てのフォルダに置く */
export async function startChrome(command) {
  const profile = mkdtempSync(join(tmpdir(), 'memoria-chrome-'));
  const child = spawn(command, optionsFor(profile), { env: { ...process.env, TZ: 'Asia/Tokyo' }, stdio: ['ignore', 'ignore', 'pipe'] });		// 本体と同じ時間帯
  const exited = new Promise((done) => { child.once('exit', done); child.once('error', done); });
  const stop = async (connection) => {
    // 聞き分けて終われば、子のプロセスも残らない
    await connection?.send('Browser.close').catch(() => {});
    connection?.close();
    const timer = setTimeout(() => child.kill('SIGKILL'), KILL_MS);
    if (!connection) child.kill();
    await exited;
    clearTimeout(timer);
    rmSync(profile, { recursive: true, force: true, maxRetries: 5 });
  };
  try {
    const connection = await Connection.open(await waitAddress(child));
    return { connection, stop: () => stop(connection) };
  } catch (error) {
    await stop(null);
    throw error;
  }
}
