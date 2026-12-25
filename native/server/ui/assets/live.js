// 長い仕事の続き (チェーン) を、画面の WebSocket で受ける (spec/interface/chain.md)。取り直すかどうかは ui.js が決める。
// 位置の知らせも同じ接続に流れるので、type が chain. で始まるものだけを見る

const FIRST_RETRY_MS = 2000;
const MAX_RETRY_MS = 60_000;

const followed = new Set();		// 続きが届くことになっている「<chain>/<call>」
const ended = new Set();		// 終わったか、読めなかったもの。もう尋ねない
const askedAs = new Map();		// 要求の番号 → 「<chain>/<call>」
let socket = null;
let nextRequest = 1;
let retryMs = FIRST_RETRY_MS;
let retryAt = 0;

/** 続きが届くことになっているか。偽なら、秒数ごとに取り直す */
export const isFollowed = (name) => followed.has(name);

/** 終わったか、読めなかったか */
export const hasEnded = (name) => ended.has(name);

function ask(name) {
  const [chain, call] = name.split('/');
  const requestId = nextRequest++;
  askedAs.set(requestId, name);
  followed.add(name);
  socket.send(JSON.stringify({ type: 'chain.read', requestId, chain, call, afterSeq: 0 }));
}

function forget(requestId) {
  const name = askedAs.get(requestId);
  followed.delete(name);
  ended.add(name);
  askedAs.delete(requestId);
}

function connect(names, onChange) {
  const made = new WebSocket(`${location.protocol === 'https:' ? 'wss:' : 'ws:'}//${location.host}/ws/locations`);
  socket = made;
  made.addEventListener('open', () => {
    for (const name of names()) if (!ended.has(name)) ask(name);
  });
  made.addEventListener('message', ({ data }) => {
    const message = JSON.parse(data);
    if (!message.type?.startsWith('chain.')) return;
    retryMs = FIRST_RETRY_MS;
    const name = askedAs.get(message.requestId);
    if (!name) return;
    if (message.type === 'chain.error' || message.envelope?.chainState !== 'pending') forget(message.requestId);
    onChange(name);
  });
  made.addEventListener('close', () => {
    socket = null;
    followed.clear();
    askedAs.clear();
    retryAt = Date.now() + retryMs;
    retryMs = Math.min(retryMs * 2, MAX_RETRY_MS);
  });
}

/**
 * 画面にあるチェーンの続きを受け始める。もう受けているものには何もしない。何度呼んでもよい。
 * names() は今の画面にある番号。onChange(番号) は、何かが進んだか終わったとき。最初の答えでも 1 度呼ぶ
 */
export function follow(names, onChange) {
  const wanted = names();
  if (wanted.length === 0) return;
  if (!socket) {
    if (Date.now() >= retryAt) connect(names, onChange);
    return;
  }
  if (socket.readyState !== WebSocket.OPEN) return;		// つながれば、そのときの番号を尋ねる
  for (const name of wanted) {
    if (!followed.has(name) && !ended.has(name)) ask(name);
  }
}
