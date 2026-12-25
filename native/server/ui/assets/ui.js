// どの画面でも使う、部分の差し替えの小さな決まり。タブの JS は、ここの enhance だけを使えば足りる。
//
//   <form data-part="cards detail">     送ったあと、返ってきた画面の同じ id の場所だけを差し替える (POST は、書かなければ "screen detail")。
//                                       返ってきた画面に無ければ消す。"card-3?" のように ? を付けると、無くても残す
//   <a data-part="detail">              同じく、リンク。番地も進める
//   <a data-append="cards">             続きのページの #cards の中身を後ろへ足し、#cards-more を差し替える
//   <form method="get" data-auto>       欄を変えたらすぐ送る (検索・並び順・日付)
//   <div id="x" data-refresh="4">       4 秒ごとに取り直す。空か、新しいほうに無ければ止まる。data-from は取り直す番地 (省けば今の画面)
//       data-chain="<chain>/<call> …"   裏の仕事の番号。続きを WebSocket で受けている間は、秒数を待たずに、進むたびに取り直す
//   <div id="x" data-load="/ui/…">      開いたあとに取りに行く (遅いもの)。返ってきた画面の同じ id の場所になる
//   <input type="hidden" name="confirm" value="消しますか？">   送る前に確かめる (parts.hpp の confirm_field)
//   <form data-plain>                   ふつうに送る (ファイルの書き出し)
//   <button data-while="読み込み中…">    送っている間の文字

import { follow, hasEnded, isFollowed } from './live.js';

const enhancers = [];

/** selector に当たる要素が画面に出たら run(要素) を呼ぶ。開いたときと、差し替えるたび。1 つの要素に 1 度だけ */
export function enhance(selector, run) {
  const done = new WeakSet();
  const apply = (root) => {
    const found = [...root.querySelectorAll(selector)];
    if (root.matches?.(selector)) found.unshift(root);
    for (const element of found) {
      if (done.has(element)) continue;
      done.add(element);
      run(element);
    }
  };
  enhancers.push(apply);
  apply(document.documentElement);
}

const KEEP_NOTICE_MS = 4000;

/** 画面の下にひと言を出す。警告は、押して消すまで残る */
export function notify(text, isWarning = false) {
  const line = document.createElement('p');
  line.className = isWarning ? 'notice warning' : 'notice';
  line.textContent = text;
  document.getElementById('notices').replaceChildren(line);
}

enhance('.notice', (line) => {
  line.addEventListener('click', () => line.remove());
  if (!line.classList.contains('warning')) setTimeout(() => line.remove(), KEEP_NOTICE_MS);
});

// ── ブックマークの鍵 ─────────────────────────────────────────────
// 公開用の名前で開いた画面からの保存と再要約には、サーバーの MEMORIA_BOOKMARK_TOKEN と同じ鍵が要る。
// 断られたときだけ尋ね、このタブを閉じるまで覚えて、自分のサーバーへの送信にだけ付ける

const KEY_NAME = 'memoria.bookmark-key';
const KEY_HEADER = 'x-memoria-bookmark-token';

function withKey(address, options) {
  const key = sessionStorage.getItem(KEY_NAME);
  if (!key || !options.method || new URL(address, location.href).origin !== location.origin) return options;
  return { ...options, headers: { ...options.headers, [KEY_HEADER]: key } };
}

/** 鍵を尋ねる。やめたら false */
function askKey() {
  const wasRefused = sessionStorage.getItem(KEY_NAME) !== null;
  sessionStorage.removeItem(KEY_NAME);
  const box = document.createElement('dialog');
  box.className = 'popup-box';
  box.innerHTML = `<form method="dialog"><h2>ブックマークの鍵</h2><p>この画面からの保存には、鍵が要ります。このタブを閉じるまで覚えます。</p>
    <p class="failure" hidden>鍵が違います</p>
    <label class="field">鍵<input type="password" autocomplete="off" required></label>
    <div class="actions"><button type="button">やめる</button><button value="send">送る</button></div></form>`;
  box.querySelector('.failure').hidden = !wasRefused;
  box.querySelector('button[type="button"]').addEventListener('click', () => box.close());
  document.body.append(box);
  return new Promise((resolve) => {
    box.addEventListener('close', () => {
      const key = box.returnValue === 'send' ? box.querySelector('input').value.trim() : '';
      box.remove();
      if (key) sessionStorage.setItem(KEY_NAME, key);
      resolve(key !== '');
    });
    box.showModal();
  });
}

async function request(address, options) {
  try {
    const response = await fetch(address, options);
    return { response, page: new DOMParser().parseFromString(await response.text(), 'text/html') };
  } catch (error) {
    if (error.name === 'AbortError') throw error;
    throw new Error('Memoria につながりません');
  }
}

const ACCEPTED = 202;
const MAY_BE_LATE = { 'x-memoria-late-answer': '1' };		// 送ると、1 秒で終わらない答えは 202 と番号で返り、後から取りに行ける

/** API を呼ばずに、画面を取ってくる。失敗なら、そのわけを投げる。書き換えと、isSlow を付けた読み込みは、何分かかっても待つ */
export async function fetchPage(address, { isSlow = false, ...options } = {}) {
  const asked = withKey(address, options);
  if (isSlow || options.method) asked.headers = { ...asked.headers, ...MAY_BE_LATE };
  let { response, page } = await request(address, asked);
  for (let isTold = true; response.status === ACCEPTED;) {
    const { chain, from } = page.getElementById('late').dataset;
    isTold = !await progress(chain, isTold, options.signal);
    ({ response, page } = await request(from, { signal: options.signal }));
  }
  if (!response.ok) {
    const reason = page.getElementById('failure');
    if (reason && 'needsKey' in reason.dataset && await askKey()) return fetchPage(address, { isSlow, ...options });
    throw new Error(reason?.textContent || `失敗しました (${response.status})`);
  }
  return { page, address: response.url, redirected: response.redirected };
}

function replace(part, page) {
  const keepsMissing = part.endsWith('?');
  const id = keepsMissing ? part.slice(0, -1) : part;
  const old = document.getElementById(id);
  const made = page.getElementById(id);
  if (!old) return;
  if (!made) {
    if (!keepsMissing) old.remove();
    return;
  }
  const focused = old.contains(document.activeElement) ? document.activeElement : null;
  const fresh = document.importNode(made, true);
  old.replaceWith(fresh);
  if (focused?.name) fresh.querySelector(`[name="${CSS.escape(focused.name)}"]`)?.focus({ preventScroll: true });
  for (const apply of enhancers) apply(fresh);
  countPicked();
}

const partsOf = (element) => (element.dataset.part || 'screen detail').split(/\s+/).filter(Boolean);

function showPage({ page }, parts) {
  for (const id of parts) replace(id, page);
  if (page.querySelector('#notices .notice')) replace('notices', page);
}

let inFlight = 0;
async function whileBusy(work) {
  document.body.classList.toggle('busy', ++inFlight > 0);
  try {
    return await work();
  } finally {
    document.body.classList.toggle('busy', --inFlight > 0);
  }
}

/** 浮かぶ窓だけのとき、フォームに画面で直に答えたときは、番地を変えない */
const movesTo = (response, parts, options) => response.address !== location.href && !(parts.length === 1 && parts[0] === 'popup') && (!options.method || response.redirected);

let opening = null;

/** 画面を取って、parts の場所を差し替える。見るだけの要求は、次のものが始まれば取りやめる (古い検索の結果で上書きしない) */
export async function openPart(address, parts, { options = {}, push = true } = {}) {
  await whileBusy(async () => {
    if (!options.method) {
      opening?.abort();
      opening = new AbortController();
      options.signal = opening.signal;
    }
    const result = await fetchPage(address, options);
    showPage(result, parts);
    if (!push || !movesTo(result, parts, options)) return;
    history.pushState(null, '', result.address);
    document.title = result.page.title;
  });
}

// ── リンクとフォーム ──────────────────────────────────────────────

const report = (error) => {
  if (error.name !== 'AbortError') notify(error.message, true);
};

function isPlainClick(event) {
  return event.button === 0 && !event.ctrlKey && !event.metaKey && !event.shiftKey && !event.altKey && !event.defaultPrevented;
}

function closePopup() {
  const popup = document.getElementById('popup');
  popup.hidden = true;
  popup.replaceChildren();
}

document.addEventListener('click', (event) => {
  if (event.target.closest?.('[data-dismiss]') || event.target.id === 'popup') {
    event.preventDefault();
    closePopup();
    return;
  }
  const link = event.target.closest?.('a[data-part], a[data-append]');
  if (!link || !isPlainClick(event)) return;
  event.preventDefault();
  const list = link.dataset.append;
  (list ? appendMore(link, list) : openPart(addressOf(link), partsOf(link))).catch(report);
});

/** 図 (SVG) の中のリンクの href は、文字ではない */
const addressOf = (link) => new URL(link.getAttribute('href'), location.href).href;

async function appendMore(link, list) {
  if (link.dataset.busy) return;
  link.dataset.busy = 'true';
  try {
    await whileBusy(async () => {
      const { page } = await fetchPage(link.href);
      const items = [...page.getElementById(list).children].map((item) => document.importNode(item, true));
      document.getElementById(list).append(...items);
      for (const item of items) for (const apply of enhancers) apply(item);
      replace(`${list}-more`, page);
    });
  } finally {
    delete link.dataset.busy;
  }
}

/** フォームの中身。confirm の欄は、聞いて「はい」なら外す。「いいえ」なら null */
function askedFields(form, submitter) {
  const fields = new FormData(form, submitter);
  const question = fields.get('confirm');
  if (question && !window.confirm(question)) return null;
  fields.delete('confirm');
  return fields;
}

/** 押したボタンの formaction などが、フォームのものより先。ボタンの formAction は、書いていないと今の番地を返すので使わない */
const written = (form, submitter, name) => submitter?.getAttribute(`form${name}`) ?? form.getAttribute(name) ?? '';

const hasFile = (fields) => [...fields.values()].some((value) => value instanceof File);

document.addEventListener('submit', (event) => {
  const form = event.target;
  const submitter = event.submitter;
  if (event.defaultPrevented || written(form, submitter, 'method') === 'dialog' || written(form, submitter, 'target') === '_blank') return;
  const address = new URL(written(form, submitter, 'action'), location.href).href;
  if (written(form, submitter, 'method').toLowerCase() !== 'post') {
    if (!('part' in form.dataset)) return;
    event.preventDefault();
    const target = new URL(address);
    target.search = new URLSearchParams([...new FormData(form, submitter)].filter(([, value]) => value !== '')).toString();
    openPart(target.href, partsOf(form)).catch(report);
    return;
  }
  const fields = askedFields(form, submitter);
  if (!fields) {
    event.preventDefault();
    return;
  }
  if ('plain' in form.dataset) {
    form.querySelector('[name="confirm"]')?.remove();
    return;
  }
  event.preventDefault();
  if (form.dataset.busy) return;		// 続けて押しても 1 度だけ送る
  form.dataset.busy = 'true';
  const label = submitter?.textContent;
  if (submitter?.dataset.while) submitter.textContent = submitter.dataset.while;
  const parts = partsOf(form);
  if (form.closest('#popup') && !parts.includes('popup')) parts.push('popup');		// 押したら窓を閉じる
  openPart(address, parts, { options: { method: 'POST', body: hasFile(fields) ? fields : new URLSearchParams(fields) } })
    .catch((error) => {
      report(error);
      if (submitter?.dataset.while) submitter.textContent = label;		// 打った文字は残してある
    })
    .finally(() => delete form.dataset.busy);
});

window.addEventListener('popstate', () => openPart(location.href, ['screen', 'detail'], { push: false }).catch((error) => { if (error.name !== 'AbortError') location.reload(); }));

document.addEventListener('keydown', (event) => {
  if (event.key !== 'Escape') return;
  const help = document.querySelector('.help[open]');
  if (!document.getElementById('popup').hidden) closePopup();
  else if (help) help.open = false;
  else document.querySelector('[data-close]')?.click();
});

// ── 欄を変えたらすぐ送るフォーム ─────────────────────────────────

const TYPING_MS = 300;

enhance('form[data-auto]', (form) => {
  let timer = null;
  const send = (delay) => {
    clearTimeout(timer);
    timer = setTimeout(() => form.requestSubmit(), delay);
  };
  form.addEventListener('input', (event) => {
    if (event.target.matches('input[type="search"], input[type="text"]')) send(TYPING_MS);
  });
  form.addEventListener('change', (event) => {
    if (!event.target.matches('input[type="search"], input[type="text"]')) send(0);
  });
});

// ── 仕事が進んだときと決まった間隔の取り直し、あとからの読み込み ──────────────────────

/** 書きかけの欄があるうちは、裏から差し替えない */
function isBeingEdited(element) {
  if (element.contains(document.activeElement) && document.activeElement.matches('input, textarea, select')) return true;
  return [...element.querySelectorAll('input:not([type="hidden"], [type="checkbox"]), textarea')].some((field) => field.value !== field.defaultValue);
}

async function refresh(address, elements) {
  let page;
  try {
    ({ page } = await fetchPage(address, { headers: { 'x-memoria-refresh': '1' } }));
  } catch {
    return;		// 次の回でまた試す
  }
  for (const element of elements) {
    if (!element.isConnected || isBeingEdited(element)) continue;
    if (page.getElementById(element.id)) replace(element.id, page);
    else delete element.dataset.refresh;		// 後ろのページの分など、もう出ていないもの
  }
}

const waitedFrom = new WeakMap();
const refreshing = new Set();
const TICK_MS = 1000;
const GATHER_MS = 300;		// 続けて進んだ分は、1 度の取り直しにまとめる
const CHECK_FOLLOWED_MS = 60_000;		// 接続が黙って切れていても、いつかは新しくなるように

const chainsOf = (element) => (element.dataset.chain ?? '').split(' ').filter(Boolean);
const shownChains = () => [...new Set([...document.querySelectorAll('[data-chain]:not([data-chain=""])')].flatMap(chainsOf).concat([...awaited.keys()]))];
let moved = new Set();		// 進んだのに、まだ取り直していない仕事

/** 続きを受けているものは進んだとき、ほかは決めた秒数がたったとき */
function isDue(element, now) {
  const chains = chainsOf(element);
  if (chains.some((name) => moved.has(name))) return true;
  if (!waitedFrom.has(element)) waitedFrom.set(element, now);
  const isTold = chains.length > 0 && chains.every(isFollowed);
  return now - waitedFrom.get(element) >= (isTold ? CHECK_FOLLOWED_MS : Number(element.dataset.refresh) * 1000);
}

function refreshDue() {
  if (document.hidden) return;
  const now = Date.now();
  const due = new Map();
  const left = new Set();
  for (const element of document.querySelectorAll('[data-refresh]:not([data-refresh=""])')) {
    if (!isDue(element, now)) continue;
    const address = new URL(element.dataset.from || location.href, location.href).href;
    if (refreshing.has(address)) {
      for (const name of chainsOf(element)) if (moved.has(name)) left.add(name);		// 取っている途中のものは、進む前の姿かもしれない
      continue;
    }
    due.set(address, [...due.get(address) ?? [], element]);
    waitedFrom.delete(element);
  }
  moved = left;
  for (const [address, elements] of due) {
    refreshing.add(address);
    refresh(address, elements).finally(() => refreshing.delete(address));
  }
}

const LATE_CHECK_MS = 3000;
const awaited = new Map();		// 後から渡される答えの番号 → 待っている人へ知らせる

/** 仕事 name が終わるまで待つ。続きを受けられないときと、終わりの知らせを当てにしない (isTold が偽の) ときは、数秒で戻る。知らせで戻れば真 */
async function progress(name, isTold, signal) {
  const start = Date.now();
  let wake = null;
  const onAbort = () => wake?.();
  signal?.addEventListener('abort', onAbort);
  if (name) awaited.set(name, () => wake?.());
  follow(shownChains, onProgress);
  while (!signal?.aborted && !(isTold && hasEnded(name)) && Date.now() - start < (isFollowed(name) ? CHECK_FOLLOWED_MS : LATE_CHECK_MS)) {
    await new Promise((done) => {
      wake = done;
      setTimeout(done, TICK_MS);
    });
  }
  awaited.delete(name);
  signal?.removeEventListener('abort', onAbort);
  return hasEnded(name);
}

let gathering = null;
function onProgress(name) {
  awaited.get(name)?.();
  moved.add(name);
  gathering ??= setTimeout(() => {
    gathering = null;
    refreshDue();
  }, GATHER_MS);
}

setInterval(() => {
  follow(shownChains, onProgress);
  refreshDue();
}, TICK_MS);
follow(shownChains, onProgress);
enhance('[data-chain]:not([data-chain=""])', () => follow(shownChains, onProgress));

enhance('[data-load]', async (element) => {
  try {
    const { page } = await fetchPage(element.dataset.load, { isSlow: true, headers: { 'x-memoria-refresh': '1' } });
    if (element.isConnected) replace(element.id, page);
  } catch (error) {
    if (!element.isConnected) return;
    const reason = document.createElement('p');
    reason.className = 'failure';
    reason.textContent = error.message;
    const again = document.createElement('button');
    again.textContent = 'もう一度';
    again.addEventListener('click', () => location.reload());
    element.replaceChildren(reason, again);
  }
});

// 中のタブが多いとき、開いているものを見える所へ
enhance('.sub-tab.active', (tab) => tab.scrollIntoView?.({ block: 'nearest', inline: 'center' }));

// 狭い画面では、左の絞り込みは押すまでたたんでおく
enhance('details.side', (side) => {
  if (matchMedia('(max-width: 760px)').matches) side.open = false;
});

// ── 一覧から選んだ数 ─────────────────────────────────────────

/** <div data-picked="ids"> は、名前が ids のチェックが 1 つでも付いている間だけ出る。中の <b> に数が入る */
function countPicked() {
  for (const bar of document.querySelectorAll('[data-picked]')) {
    const count = document.querySelectorAll(`input[name="${CSS.escape(bar.dataset.picked)}"]:checked`).length;
    bar.hidden = count === 0;
    const number = bar.querySelector('b');
    if (number) number.textContent = String(count);
  }
}

document.addEventListener('change', countPicked);
enhance('[data-picked]', countPicked);
document.addEventListener('reset', () => setTimeout(countPicked));
