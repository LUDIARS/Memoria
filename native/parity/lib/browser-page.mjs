// 本物の Chrome のページ 1 枚。画面を開き、人と同じに押して打ち、起きた失敗を集める
import assert from 'node:assert/strict';
import { writeFileSync } from 'node:fs';

const LOAD_MS = 20_000;
const HAPPEN_MS = 8_000;
const QUIET_MS = 150;			// これだけの間、読み込みが無ければ落ち着いたとみなす
const SETTLE_MS = 4_000;
const STEP_MS = 30;
const TALLEST_IMAGE = 3_000;
const SEEN_TUTORIAL = "localStorage.setItem('memoria.tutorial.shown', '1')";		// 初めての端末に出る案内で、画面を覆わない

export const SIZES = {
  pc: { width: 1280, height: 900, mobile: false },
  phone: { width: 390, height: 844, mobile: true },
};

const wait = (ms) => new Promise((done) => { setTimeout(done, ms); });
const headerOf = (headers, name) => Object.entries(headers ?? {}).find(([key]) => key.toLowerCase() === name)?.[1];

export class BrowserPage {
  /** 今の画面を開いてから起きた失敗 (CSP に止められたもの・JS の例外・読み込めないファイルなど) */
  problems = [];
  /** 今の画面を開いてから送った要求 { method, url, origin, status }。転送は 1 つずつ */
  requests = [];
  /** 止めた、外への要求の出所 */
  outside = new Set();
  /** 出た確かめの窓の文。答えは answers から順に取る */
  questions = [];
  answers = [];

  #connection;
  #sessionId;
  #base;
  #replies;
  #running = new Map();
  #sent = new Map();
  #loaded = null;

  /** replies は、外への要求への偽の答え [{ matches(url), type, body }]。どれにも当たらなければ止める */
  static async open({ connection }, base, { size = SIZES.pc, isFirstVisit = false, replies = [] } = {}) {
    const page = new BrowserPage(connection, base, replies);
    await page.#start(size, isFirstVisit);
    return page;
  }

  constructor(connection, base, replies) {
    this.#connection = connection;
    this.#base = base;
    this.#replies = replies;
  }

  async #start(size, isFirstVisit) {
    const { targetId } = await this.#connection.send('Target.createTarget', { url: 'about:blank' });
    this.targetId = targetId;
    this.#sessionId = (await this.#connection.send('Target.attachToTarget', { targetId, flatten: true })).sessionId;
    this.#connection.listen(this.#sessionId, (method, params) => this.#notice(method, params));
    for (const domain of ['Page', 'Runtime', 'Log', 'Network']) await this.send(`${domain}.enable`);
    await this.send('Fetch.enable', { patterns: [{ urlPattern: '*' }] });
    await this.send('Emulation.setTimezoneOverride', { timezoneId: 'Asia/Tokyo' });
    await this.send('Emulation.setFocusEmulationEnabled', { enabled: true });		// 見えていないページだと、定期の取り直しが止まる
    if (!isFirstVisit) await this.send('Page.addScriptToEvaluateOnNewDocument', { source: `try { ${SEEN_TUTORIAL}; } catch { /* 始めの空のページ */ }` });
    await this.resize(size);
  }

  send(method, params) {
    return this.#connection.send(method, params, this.#sessionId);
  }

  async close() {
    await this.#connection.send('Target.closeTarget', { targetId: this.targetId });
  }

  async resize({ width, height, mobile }) {
    this.size = { width, height };
    await this.send('Emulation.setDeviceMetricsOverride', { width, height, deviceScaleFactor: 1, mobile });
  }

  // ── 知らせを受ける ───────────────────────────────────────────

  #notice(method, params) {
    if (method === 'Fetch.requestPaused') this.#pass(params).catch(() => {});		// 閉じたあとのページの分
    else if (method.startsWith('Network.')) this.#noteNetwork(method, params);
    else if (method === 'Page.loadEventFired') this.#loaded?.();
    else if (method === 'Page.javascriptDialogOpening') this.#answer(params).catch(() => {});
    else if (method === 'Runtime.exceptionThrown') {
      const { text, exception, url } = params.exceptionDetails;
      this.problems.push(`JS の例外: ${exception?.description?.split('\n').slice(0, 3).join(' ') ?? text}${url ? ` (${url})` : ''}`);
    } else if (method === 'Runtime.consoleAPICalled' && params.type === 'error') {
      this.problems.push(`console.error: ${params.args.map((one) => one.value ?? one.description).join(' ')}`);
    } else if (method === 'Log.entryAdded') this.#noteLog(params.entry);
  }

  /** 読み込めないファイルは Network の知らせで見る。CSP に止められたものは、ここに source: security で出る */
  #noteLog({ level, source, text }) {
    if (level === 'error' && (source !== 'network' || text.startsWith('WebSocket'))) this.problems.push(`${source}: ${text}`);
  }

  async #pass({ requestId, request: { url } }) {
    if (url.startsWith(`${this.#base}/`) || /^(data|blob):/.test(url)) return this.send('Fetch.continueRequest', { requestId });
    const reply = this.#replies.find(({ matches }) => matches(url));
    if (reply) {
      const responseHeaders = [{ name: 'content-type', value: reply.type }];
      return this.send('Fetch.fulfillRequest', { requestId, responseCode: 200, responseHeaders, body: Buffer.from(reply.body).toString('base64') });
    }
    this.outside.add(new URL(url).origin);
    return this.send('Fetch.failRequest', { requestId, errorReason: 'BlockedByClient' });
  }

  async #answer({ message }) {
    this.questions.push(message);
    if (this.answers.length === 0) this.problems.push(`出るはずの無い窓: ${message}`);
    await this.send('Page.handleJavaScriptDialog', { accept: this.answers.shift() ?? false });
  }

  #noteNetwork(method, params) {
    const id = params.requestId;
    if (method === 'Network.requestWillBeSent') {
      if (params.redirectResponse) this.#sent.get(id).status = params.redirectResponse.status;
      const { method: verb, url, headers } = params.request;
      const request = { id, method: verb, url, origin: headerOf(headers, 'origin'), status: null };
      this.requests.push(request);
      this.#sent.set(id, request);
      this.#running.set(id, url);
    } else if (method === 'Network.requestWillBeSentExtraInfo') {
      // 本当に送った見出しは、こちらだけに入る。どちらの知らせが先に来るかは決まっていない
      this.extraHeaders.push({ id, headers: params.headers });
    } else if (method === 'Network.responseReceived') {
      const { url, status } = params.response;
      const request = this.#sent.get(id);
      if (request) request.status = status;
      if (status >= 400 && url.startsWith(this.#base)) this.problems.push(`読み込めない: ${status} ${url.slice(this.#base.length)}`);
    } else if (method === 'Network.loadingFinished') this.#running.delete(id);
    else if (method === 'Network.loadingFailed') {
      const url = this.#running.get(id);
      this.#running.delete(id);
      const isStopped = params.canceled || params.errorText === 'net::ERR_ABORTED';		// 画面を移ったための取りやめ
      if (!isStopped && url?.startsWith(this.#base)) this.problems.push(`読み込めない: ${params.errorText} ${url.slice(this.#base.length)}`);
    }
  }

  extraHeaders = [];

  /** 送った書き換えの要求と、実際に付いた Origin */
  get posts() {
    return this.requests.filter(({ method }) => method === 'POST').map((request) => {
      const extra = this.extraHeaders.find(({ id }) => id === request.id);
      return { ...request, origin: headerOf(extra?.headers, 'origin') ?? request.origin };
    });
  }

  // ── 開く・待つ ───────────────────────────────────────────

  /** 番地を開き、読み込みが落ち着くまで待つ。前の画面の記録は捨てる */
  async goto(path) {
    this.problems = [];
    this.requests = [];
    this.extraHeaders = [];
    await this.#untilLoaded(path, async () => {
      const { errorText } = await this.send('Page.navigate', { url: new URL(path, this.#base).href });
      if (errorText) throw new Error(`${path} を開けません: ${errorText}`);
    });
  }

  /** act をして、次の画面が読み込まれるまで待つ (部分の差し替えではなく、画面ごと移るとき) */
  async leaves(what, act) {
    await this.#untilLoaded(what, act);
  }

  async #untilLoaded(what, act) {
    let timer = null;
    const loaded = new Promise((done, fail) => {
      this.#loaded = done;
      timer = setTimeout(() => fail(new Error(`${what}: ${LOAD_MS / 1000} 秒待っても読み込みが終わりません`)), LOAD_MS);
    });
    try {
      await Promise.all([loaded, act()]);
    } finally {
      clearTimeout(timer);
      this.#loaded = null;
    }
    await this.settle();
  }

  /** 開いたあとの読み込み (data-load・画像) が途切れるまで待つ。終わらないものがあっても、そこで先へ進む */
  async settle() {
    const deadline = Date.now() + SETTLE_MS;
    for (let quietSince = Date.now(); Date.now() - quietSince < QUIET_MS && Date.now() < deadline;) {
      await wait(STEP_MS);
      if (this.#running.size > 0) quietSince = Date.now();
    }
    this.#running.clear();
  }

  /** ページの中で run(...values) を動かした答え */
  async evaluate(run, ...values) {
    const { result, exceptionDetails } = await this.send('Runtime.evaluate', {
      expression: `(${run})(${values.map((value) => JSON.stringify(value)).join(', ')})`, returnByValue: true, awaitPromise: true, userGesture: true,
    });
    if (exceptionDetails) throw new Error(`ページの中で失敗: ${exceptionDetails.exception?.description ?? exceptionDetails.text}`);
    return result.value;
  }

  /** ページの中の run(...values) が真になるまで待ち、その値を返す */
  async until(what, run, ...values) {
    for (const deadline = Date.now() + HAPPEN_MS; Date.now() < deadline; await wait(STEP_MS)) {
      const found = await this.evaluate(run, ...values).catch((error) => {
        if (/context|navigated/i.test(error.message)) return null;		// 画面が移るところ
        throw error;
      });
      if (found) return found;
    }
    return assert.fail(`起きなかったこと: ${what}${this.problems.length > 0 ? ` (${this.problems.join(' / ')})` : ''}`);
  }

  has(selector) {
    return this.until(`${selector} が出る`, (wanted) => Boolean(document.querySelector(wanted)), selector);
  }

  hasNo(selector) {
    return this.until(`${selector} が消える`, (gone) => !document.querySelector(gone), selector);
  }

  text(selector) {
    return this.evaluate((wanted) => document.querySelector(wanted)?.textContent.trim() ?? null, selector);
  }

  // ── 押す・打つ ───────────────────────────────────────────

  /** まん中を、本物のマウスの動きで押す。ほかのものに隠れていれば失敗 */
  async click(selector) {
    await this.has(selector);
    const spot = await this.evaluate((wanted) => {
      const element = document.querySelector(wanted);
      element.scrollIntoView({ block: 'center', inline: 'center', behavior: 'instant' });
      const box = element.getBoundingClientRect();
      const [x, y] = [box.left + box.width / 2, box.top + box.height / 2];
      const top = document.elementFromPoint(x, y);
      return { x, y, over: element.contains(top) ? null : top?.outerHTML.slice(0, 200) ?? '何も無い' };
    }, selector);
    assert.equal(spot.over, null, `${selector} が隠れていて押せない`);
    const { x, y } = spot;
    await this.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x, y });
    for (const type of ['mousePressed', 'mouseReleased']) await this.send('Input.dispatchMouseEvent', { type, x, y, button: 'left', clickCount: 1 });
  }

  /** 欄の中身を選んで、text に打ち替える */
  async fill(selector, text) {
    await this.has(selector);
    await this.evaluate((wanted) => { const field = document.querySelector(wanted); field.focus(); field.select(); }, selector);
    await this.send('Input.insertText', { text });
  }

  async chooseFiles(selector, files) {
    await this.has(selector);
    const { result } = await this.send('Runtime.evaluate', { expression: `document.querySelector(${JSON.stringify(selector)})` });
    await this.send('DOM.setFileInputFiles', { objectId: result.objectId, files });
  }

  // ── 見た目 ─────────────────────────────────────────────

  /** 横にはみ出していれば、その幅と、はみ出させているもの。無ければ null */
  overflow() {
    return this.evaluate(() => {
      const { scrollWidth, clientWidth } = document.documentElement;
      if (scrollWidth <= clientWidth) return null;
      const isCut = (element) => {
        for (let one = element.parentElement; one && one !== document.body; one = one.parentElement) if (getComputedStyle(one).overflowX !== 'visible') return true;
        return false;
      };
      const wide = [...document.body.querySelectorAll('*')].filter((one) => one.getBoundingClientRect().right > clientWidth + 1 && !isCut(one));
      const name = (one) => `${one.localName}${one.id && `#${one.id}`}${[...one.classList].map((part) => `.${part}`).join('')} (右端 ${Math.round(one.getBoundingClientRect().right)})`;
      return `幅 ${clientWidth} に ${scrollWidth}: ${wide.slice(0, 3).map(name).join('、') || '(見つからない)'}`;
    });
  }

  /** 上から TALLEST_IMAGE までの画像 */
  async shoot(path) {
    const { cssContentSize } = await this.send('Page.getLayoutMetrics');
    const height = Math.min(Math.max(Math.ceil(cssContentSize.height), this.size.height), TALLEST_IMAGE);
    const { data } = await this.send('Page.captureScreenshot', { format: 'png', captureBeyondViewport: true, clip: { x: 0, y: 0, width: this.size.width, height, scale: 1 } });
    writeFileSync(path, Buffer.from(data, 'base64'));
  }
}
