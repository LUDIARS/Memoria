// 作業場所: 選んだ場所の名前と住所、いまの WiFi を欄に入れる。<form data-position> は、送る前に緯度と経度を入れる
import { enhance, notify } from './ui.js';
import { currentPosition } from './maps.js';

async function readJson(address, options) {
  const response = await fetch(address, options);
  const body = await response.json().catch(() => ({}));
  if (!response.ok) throw new Error(body.error || `失敗しました (${response.status})`);
  return body;
}

const placeAt = ({ lat: latitude, lng: longitude }) => readJson('/api/work-locations/resolve-place', {
  method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify({ latitude, longitude }),
});

enhance('form[data-workplace]', (form) => {
  const status = form.querySelector('[data-status="position"]');
  const fill = async ({ detail }) => {
    status.textContent = '場所の名前を調べています…';
    const place = await placeAt(detail).catch(() => ({}));
    form.elements.name.value ||= place.name ?? '';
    form.elements.address.value ||= place.address ?? '';
    status.textContent = place.address || place.name ? '空いていた名前と住所を入れました' : '位置だけを入れました';
  };
  form.addEventListener('position-found', fill);
  form.addEventListener('place-picked', fill);
  if ('atOnce' in form.dataset) form.querySelector('[data-here]').click();
});

async function addWifi(field) {
  const { supported, ssid } = await readJson('/api/wifi/current');
  if (supported === false) return '作業場所の機能が切られています (設定のプライバシー)';
  if (!ssid) return 'つながっている WiFi が見つかりませんでした';
  const names = field.value.split(',').map((name) => name.trim()).filter(Boolean);
  if (names.some((name) => name.toLowerCase() === ssid.toLowerCase())) return `「${ssid}」はもう入っています`;
  field.value = [...names, ssid].join(', ');
  return `「${ssid}」を足しました`;
}

enhance('[data-fill-wifi]', (button) => {
  const status = button.form.querySelector('[data-status="wifi"]');
  button.addEventListener('click', async () => {
    button.disabled = true;
    status.textContent = '調べています…';
    status.textContent = await addWifi(button.form.elements.wifi_ssids).catch((error) => error.message);
    button.disabled = false;
  });
});

enhance('form[data-position]', (form) => {
  const { latitude, longitude } = form.elements;
  let isAsking = false;
  form.addEventListener('submit', async (event) => {
    if (latitude.value !== '') return;		// 下で入れてから送り直したもの。ui.js に任せる
    event.preventDefault();
    if (isAsking) return;
    isAsking = true;
    notify('現在地を調べています…');
    try {
      const at = await currentPosition();
      latitude.value = at.lat;
      longitude.value = at.lng;
      form.requestSubmit(event.submitter ?? undefined);
    } catch (error) {
      notify(error.message, true);
    } finally {
      isAsking = false;
      latitude.value = '';		// 次に押したときは、また調べる
      longitude.value = '';
    }
  });
});
