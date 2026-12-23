// 設定 > 通知: ブラウザの登録 (PushManager) を取って、フォームの欄に入れて送る
import { enhance, notify } from './ui.js';
import { worker } from './pwa.js';

function keyBytes(base64Url) {
  const base64 = base64Url.replace(/-/g, '+').replace(/_/g, '/').padEnd(Math.ceil(base64Url.length / 4) * 4, '=');
  return Uint8Array.from(atob(base64), (one) => one.charCodeAt(0));
}

async function subscribe(publicKey) {
  if (!('Notification' in window) || !('PushManager' in window)) throw new Error('この端末は通知に対応していません (iOS は 16.4 以降で、ホーム画面に追加してから)');
  const registration = await worker();
  const permission = await Notification.requestPermission();
  if (permission !== 'granted') throw new Error('通知が許可されませんでした');
  if (!publicKey) throw new Error('サーバの通知の鍵がありません');
  const known = await registration.pushManager.getSubscription();
  return (known ?? await registration.pushManager.subscribe({ userVisibleOnly: true, applicationServerKey: keyBytes(publicKey) })).toJSON();
}

enhance('#subscribe', (form) => {
  form.addEventListener('submit', (event) => {
    if (form.elements.endpoint.value) return;
    event.preventDefault();
    subscribe(form.dataset.key).then(({ endpoint, keys }) => {
      form.elements.p256dh.value = keys.p256dh;
      form.elements.auth.value = keys.auth;
      form.elements.endpoint.value = endpoint;
      form.requestSubmit();
    }).catch((error) => notify(error.message, true));
  });
});
