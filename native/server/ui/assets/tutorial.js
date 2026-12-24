// はじめての案内: 通知の許可の様子と、ブラウザごとの拡張機能のページ
import { enhance, notify } from './ui.js';

enhance('#notice-permission', (line) => {
  if (!('Notification' in window)) line.textContent = 'このブラウザは通知に対応していません';
  else if (Notification.permission === 'granted') line.textContent = '✓ 許可してあります';
  else if (Notification.permission === 'denied') line.textContent = '✕ 断ってあります (ブラウザの設定で直せます)';
});

const NOTE_FIREFOX = '⚠ この拡張は Chrome 向けなので、Firefox では動かない所があるかもしれません。';
const NOTE_SAFARI = '⚠ この拡張は Safari では使えません。Memoria を「ホーム画面に追加」して、共有のメニューから保存してください。';

/** 番地の無いブラウザは、拡張を入れられない */
function browserPage(agent) {
  if (/Edg\//.test(agent)) return { page: 'edge://extensions' };
  if (/OPR\//.test(agent)) return { page: 'opera://extensions' };
  if (navigator.brave) return { page: 'brave://extensions' };
  if (/Firefox\//.test(agent)) return { page: 'about:addons', note: NOTE_FIREFOX };
  if (/Safari\//.test(agent) && !/Chrom(e|ium)\//.test(agent)) return { note: NOTE_SAFARI };
  return { page: 'chrome://extensions' };
}

enhance('#extension-page', (code) => {
  const { page, note } = browserPage(navigator.userAgent);
  const button = document.getElementById('copy-extension-page');
  code.textContent = page ?? '(このブラウザにはありません)';
  button.hidden = !page;
  if (note) document.getElementById('extension-note').textContent = note;
  button.addEventListener('click', async () => {
    try {
      await navigator.clipboard.writeText(page);
      notify('番地を写しました。新しいタブのアドレス欄に貼ってください');
    } catch {
      notify(`写せませんでした。${page} を、新しいタブのアドレス欄に入れてください`, true);
    }
  });
});
