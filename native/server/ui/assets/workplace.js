// 作業場所: 現在地と、いまの WiFi を欄に入れる。<form data-position> は、送る前に緯度と経度を入れる
import { enhance, notify } from './ui.js';

const WAIT = { enableHighAccuracy: true, timeout: 12_000, maximumAge: 30_000 };
const REFUSED = 1;		// GeolocationPositionError.PERMISSION_DENIED
const SHOWN_DIGITS = 6;

/** ブラウザの現在地。まだ許していなければ、ブラウザが聞く */
function currentPosition() {
  if (!navigator.geolocation) return Promise.reject(new Error('このブラウザでは現在地を取れません'));
  return new Promise((resolve, reject) => {
    navigator.geolocation.getCurrentPosition(({ coords }) => resolve(coords),
      (error) => reject(new Error(error.code === REFUSED ? '現在地を取れませんでした。ブラウザで位置情報を許可してください' : '現在地を取れませんでした。少し待ってから、もう一度試してください')), WAIT);
  });
}

async function readJson(address, options) {
  const response = await fetch(address, options);
  const body = await response.json().catch(() => ({}));
  if (!response.ok) throw new Error(body.error || `失敗しました (${response.status})`);
  return body;
}

const placeAt = ({ latitude, longitude }) => readJson('/api/work-locations/resolve-place', {
  method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify({ latitude, longitude }),
});

/** button を押したら run を動かし、途中と結果を data-status の所に出す */
function onPress(button, name, run) {
  const status = button.form.querySelector(`[data-status="${name}"]`);
  const show = (text) => { status.textContent = text; };
  const press = async () => {
    button.disabled = true;
    try {
      show(await run(button.form.elements, show));
    } catch (error) {
      show(error.message);
    } finally {
      button.disabled = false;
    }
  };
  button.addEventListener('click', press);
  return press;
}

enhance('[data-fill-position]', (button) => {
  const press = onPress(button, 'position', async (fields, show) => {
    show('現在地を調べています…');
    const at = await currentPosition();
    fields.latitude.value = at.latitude.toFixed(SHOWN_DIGITS);
    fields.longitude.value = at.longitude.toFixed(SHOWN_DIGITS);
    show('場所の名前を調べています…');
    const place = await placeAt(at).catch(() => ({}));
    fields.name.value ||= place.name ?? '';
    fields.address.value ||= place.address ?? '';
    return place.name ? `入れました: ${place.name}` : '位置だけを入れました';
  });
  if ('atOnce' in button.dataset) press();
});

enhance('[data-fill-wifi]', (button) => {
  onPress(button, 'wifi', async (fields, show) => {
    show('調べています…');
    const { supported, ssid } = await readJson('/api/wifi/current');
    if (supported === false) return '作業場所の機能が切られています (設定のプライバシー)';
    if (!ssid) return 'つながっている WiFi が見つかりませんでした';
    const names = fields.wifi_ssids.value.split(',').map((name) => name.trim()).filter(Boolean);
    if (names.some((name) => name.toLowerCase() === ssid.toLowerCase())) return `「${ssid}」はもう入っています`;
    fields.wifi_ssids.value = [...names, ssid].join(', ');
    return `「${ssid}」を足しました`;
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
      latitude.value = at.latitude;
      longitude.value = at.longitude;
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
