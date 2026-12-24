// 画面で起きた失敗を、このブラウザのタブを閉じるまで覚えておく。「ログ > エラー」(worklog-errors.js) が出す。
// サーバが断った要求はサーバに残るので、ここではサーバへ届かなかったものと、画面の JS の失敗だけ。文の中身や入力は残さない
const KEY = 'memoria.pageErrors.v1';
const KEPT = 100;
const MAX_PATH = 300;
const LONG_ID = /[\w-]{40,}/g;		// 鍵かもしれない長い文字は伏せる

/** 新しい順の { at, kind, path } */
export function pageErrors() {
  try {
    return JSON.parse(sessionStorage.getItem(KEY)) ?? [];
  } catch {
    return [];
  }
}

let count = 0;

function showLink() {
  let link = document.getElementById('page-errors-link');
  if (!link) {
    link = document.createElement('a');
    link.id = 'page-errors-link';
    link.className = 'button ghost';
    link.href = '/ui/worklog/errors';
    document.querySelector('.topbar-controls')?.prepend(link);
  }
  link.textContent = `⚠ エラーを確認 (${count})`;
}

function record(kind, path) {
  const entry = { at: new Date().toISOString(), kind, path: path.replace(LONG_ID, ':id').slice(0, MAX_PATH) };
  try {
    sessionStorage.setItem(KEY, JSON.stringify([entry, ...pageErrors()].slice(0, KEPT)));
  } catch { /* 覚えられないだけ */ }
  count += 1;
  showLink();
}

const isAbort = (error) => error?.name === 'AbortError';

const send = window.fetch;
window.fetch = async (input, options) => {
  try {
    return await send.call(window, input, options);
  } catch (error) {
    const url = new URL(input instanceof Request ? input.url : input, location.href);
    if (!isAbort(error) && url.origin === location.origin) record('サーバにつながりません', url.pathname);
    throw error;
  }
};
window.addEventListener('error', () => record('画面の実行エラー', location.pathname));
window.addEventListener('unhandledrejection', (event) => {
  if (!isAbort(event.reason)) record('画面の処理のエラー', location.pathname);
});
