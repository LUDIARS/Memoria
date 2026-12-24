// browser.mjs の道具を、Chrome の代わりに決まった答えを返す相手で確かめる: node --test native/parity/browser-tool.test.mjs
import assert from 'node:assert/strict';
import { createServer } from 'node:http';
import { test } from 'node:test';

import { BrowserPage, SIZES } from './lib/browser-page.mjs';
import { Connection } from './lib/chrome.mjs';
import { listScreens } from './lib/screen-list.mjs';

const BASE = 'http://localhost:5180';

/** WebSocket の代わり。answers[命令] が返すものを答えにし、届いた命令を calls に残す */
class FakeChrome extends EventTarget {
  readyState = WebSocket.OPEN;
  calls = [];
  answers = { 'Target.createTarget': () => ({ targetId: 't' }), 'Target.attachToTarget': () => ({ sessionId: 's' }) };

  send(text) {
    const { id, method, params, sessionId } = JSON.parse(text);
    this.calls.push({ method, params, sessionId });
    queueMicrotask(() => {
      const answer = this.answers[method]?.(params) ?? {};
      if (!answer.isSilent) this.#deliver({ id, ...answer.error ? { error: answer.error } : { result: answer } });
    });
  }

  tell(method, params = {}, sessionId = 's') {
    this.#deliver({ method, params, sessionId });
  }

  close() {
    this.readyState = WebSocket.CLOSED;
    this.dispatchEvent(new Event('close'));
  }

  sent(method) {
    return this.calls.filter((call) => call.method === method).map((call) => call.params);
  }

  #deliver(message) {
    this.dispatchEvent(new MessageEvent('message', { data: JSON.stringify(message) }));
  }
}

async function openPage(options) {
  const chrome = new FakeChrome();
  const connection = new Connection(chrome);
  return { chrome, connection, page: await BrowserPage.open({ connection }, BASE, options) };
}

const turn = () => new Promise((done) => { setTimeout(done, 5); });
const request = (url, { id = url, method = 'GET', redirectResponse } = {}) => ({ requestId: id, request: { url, method, headers: {} }, redirectResponse });

test('命令には、自分の番号の答えが返る。断られたら、その命令の名前で失敗する', async () => {
  const chrome = new FakeChrome();
  const connection = new Connection(chrome);
  chrome.answers['A.one'] = ({ x }) => ({ x });
  chrome.answers['A.bad'] = () => ({ error: { message: 'だめ' } });
  chrome.answers['A.silent'] = () => ({ isSilent: true });
  assert.deepEqual(await Promise.all([connection.send('A.one', { x: 1 }), connection.send('A.one', { x: 2 })]), [{ x: 1 }, { x: 2 }]);
  await assert.rejects(connection.send('A.bad'), /A\.bad: だめ/);
  const waiting = assert.rejects(connection.send('A.silent'), /A\.silent: Chrome との接続が切れました/);
  await turn();
  chrome.close();
  await waiting;
  await assert.rejects(connection.send('A.one'), /接続が切れています/);
});

test('外への要求は止め、偽の答えのあるものだけに答える', async () => {
  const reply = { matches: (url) => url.startsWith('https://maps.test/'), type: 'text/javascript', body: 'あ' };
  const { chrome, page } = await openPage({ replies: [reply] });
  for (const [requestId, url] of [['1', `${BASE}/ui/`], ['2', 'http://localhost:51800/'], ['3', 'https://a.test/x.png'], ['4', 'https://maps.test/js'], ['5', 'data:,x']]) chrome.tell('Fetch.requestPaused', { requestId, request: { url } });
  await turn();
  assert.deepEqual(chrome.sent('Fetch.continueRequest').map((one) => one.requestId), ['1', '5']);
  assert.deepEqual(chrome.sent('Fetch.failRequest').map((one) => one.requestId), ['2', '3']);
  assert.deepEqual([...page.outside], ['http://localhost:51800', 'https://a.test']);
  assert.equal(Buffer.from(chrome.sent('Fetch.fulfillRequest')[0].body, 'base64').toString(), 'あ');
});

test('CSP・例外・console.error・読み込めないファイルを集める。外の画像と、移るときの取りやめは数えない', async () => {
  const { chrome, page } = await openPage();
  chrome.tell('Log.entryAdded', { entry: { level: 'error', source: 'security', text: 'violates the Content Security Policy' } });
  chrome.tell('Log.entryAdded', { entry: { level: 'error', source: 'network', text: 'Failed to load resource' } });		// Network の知らせで数える
  chrome.tell('Log.entryAdded', { entry: { level: 'warning', source: 'other', text: 'ただの注意' } });
  chrome.tell('Runtime.exceptionThrown', { exceptionDetails: { text: 'Uncaught', exception: { description: 'Error: x\n  at a' } } });
  chrome.tell('Runtime.consoleAPICalled', { type: 'error', args: [{ value: 'だめ' }] });
  chrome.tell('Network.requestWillBeSent', request(`${BASE}/a.css`));
  chrome.tell('Network.responseReceived', { requestId: `${BASE}/a.css`, response: { url: `${BASE}/a.css`, status: 404 } });
  for (const [url, failed] of [[`${BASE}/b.js`, { errorText: 'net::ERR_FAILED' }], [`${BASE}/c`, { errorText: 'net::ERR_ABORTED' }], ['https://a.test/x.png', { errorText: 'net::ERR_BLOCKED_BY_CLIENT' }]]) {
    chrome.tell('Network.requestWillBeSent', request(url));
    chrome.tell('Network.loadingFailed', { requestId: url, ...failed });
  }
  assert.deepEqual(page.problems, [
    'security: violates the Content Security Policy', 'JS の例外: Error: x   at a', 'console.error: だめ', '読み込めない: 404 /a.css', '読み込めない: net::ERR_FAILED /b.js',
  ]);
});

test('送ったフォームは、本当に付いた Origin と、転送の前の状態コードで見る', async () => {
  const { chrome, page } = await openPage();
  chrome.tell('Network.requestWillBeSentExtraInfo', { requestId: 'p', headers: { Origin: BASE } });
  chrome.tell('Network.requestWillBeSent', request(`${BASE}/ui/x`, { id: 'p', method: 'POST' }));
  chrome.tell('Network.requestWillBeSent', request(`${BASE}/ui/`, { id: 'p', redirectResponse: { status: 303 } }));
  chrome.tell('Network.responseReceived', { requestId: 'p', response: { url: `${BASE}/ui/`, status: 200 } });
  assert.deepEqual(page.posts, [{ id: 'p', method: 'POST', url: `${BASE}/ui/x`, origin: BASE, status: 303 }]);
  assert.equal(page.requests[1].status, 200);
});

test('確かめの窓には、用意した答えを順に返す。用意の無い窓は断って、失敗に数える', async () => {
  const { chrome, page } = await openPage();
  page.answers = [true];
  for (const message of ['消しますか？', '知らない窓']) {
    chrome.tell('Page.javascriptDialogOpening', { message });
    await turn();
  }
  assert.deepEqual(chrome.sent('Page.handleJavaScriptDialog'), [{ accept: true }, { accept: false }]);
  assert.deepEqual(page.problems, ['出るはずの無い窓: 知らない窓']);
});

test('番地を開くと、読み込みが途切れるまで待つ。前の画面の失敗は残さない', async () => {
  const { chrome, page } = await openPage({ size: SIZES.phone });
  assert.equal(chrome.sent('Emulation.setDeviceMetricsOverride')[0].width, 390);
  page.problems.push('前の画面');
  let isQuiet = false;
  chrome.answers['Page.navigate'] = ({ url }) => {
    chrome.tell('Network.requestWillBeSent', request(`${BASE}/late`));
    setTimeout(() => chrome.tell('Page.loadEventFired'), 10);
    setTimeout(() => { isQuiet = true; chrome.tell('Network.loadingFinished', { requestId: `${BASE}/late` }); }, 250);
    return { url };
  };
  await page.goto('/ui/dig');
  assert(isQuiet);
  assert.deepEqual(chrome.sent('Page.navigate'), [{ url: `${BASE}/ui/dig` }]);
  assert.deepEqual(page.problems, []);
  chrome.answers['Page.navigate'] = () => ({ errorText: 'net::ERR_CONNECTION_REFUSED' });
  await assert.rejects(page.goto('/ui/dig'), /開けません: net::ERR_CONNECTION_REFUSED/);
});

test('隠れているボタンは押さない', async () => {
  const { chrome, page } = await openPage();
  const spot = { x: 5, y: 6, over: null };
  chrome.answers['Runtime.evaluate'] = ({ expression }) => ({ result: { value: expression.includes('elementFromPoint') ? spot : true } });
  await page.click('#a');
  assert.deepEqual(chrome.sent('Input.dispatchMouseEvent').map(({ type, x, y }) => `${type} ${x} ${y}`), ['mouseMoved 5 6', 'mousePressed 5 6', 'mouseReleased 5 6']);
  spot.over = '<div>';
  await assert.rejects(page.click('#a'), /#a が隠れていて押せない/);
});

test('画面の一覧: リンクをたどり、番号と日付だけの違いは 1 つにする。開けないリンクは知らせる', async () => {
  const PAGES = {
    '/ui/a': '<a class="x" href="/ui/a?open=1">1</a><a href="/ui/a?open=2">2</a><a href="/ui/a/3/edit">3</a><a href="/ui/a/4/edit">4</a><a href="/ui/a?open=1&amp;sort=x">並び</a><a href="/api/a">外</a>',
    '/ui/a/3/edit': '<a href="/ui/b">別</a><a href="/ui/a/gone">無い</a><a href="/ui/a/file" download>書き出し</a>',
  };
  const server = createServer((req, res) => {
    const path = req.url.split('?')[0];
    res.writeHead(path === '/ui/a/gone' ? 404 : 200).end(PAGES[path] ?? '');
  });
  await new Promise((done) => { server.listen(0, '127.0.0.1', done); });
  try {
    const { screens, problems } = await listScreens(`http://127.0.0.1:${server.address().port}`, ['/ui/a'], (path) => path.startsWith('/ui/a'));
    assert.deepEqual(screens, ['/ui/a', '/ui/a?open=1', '/ui/a/3/edit', '/ui/a?open=1&sort=x', '/ui/a/gone']);
    assert.deepEqual(problems, ['/ui/a/gone: リンクをたどると 404']);
  } finally {
    server.close();
  }
});
