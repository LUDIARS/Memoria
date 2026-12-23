// Service Worker の登録 (通知を受けるのと、画面をいつも新しく取るため)。登録は 1 つを使い回す
let registration = null;

export function worker() {
  if (!('serviceWorker' in navigator)) return Promise.reject(new Error('この端末は Service Worker に対応していません'));
  registration ??= navigator.serviceWorker.register('/sw.js', { scope: '/', updateViaCache: 'none' }).catch((error) => {
    registration = null;
    throw error;
  });
  return registration;
}

// 使えない端末や、https でない番地で開いたときは、通知が来ないだけ
worker().then((found) => found.update()).catch(() => {});
