// Google の地図と現在地。地図を出す JS は、どれもここを通す。
//
//   const maps = await loadMaps();               google.maps。鍵が設定に無ければ null。読み込めなければ、わけを投げる
//   const { map, isNew } = placeMap('名前', 箱, { center: { lat, lng }, zoom });
//                                                箱の中に地図を出す。同じ名前の地図は 1 枚だけ作り、次からは箱へ移して使う
//                                                (作るたびに Google の料金の対象になるため)。押したときの処理は、isNew のときだけ付ける
//   await currentPosition();                     ボタンを押したとき。ブラウザが許可を聞くことがある → { lat, lng }
//   await knownPosition();                       もう許可があるときだけ。聞かずに、無ければ null
import { notify } from './ui.js';

export const TOKYO_STATION = { lat: 35.681, lng: 139.767 };

const CALLBACK = 'memoriaMapsReady';

function addScript(key) {
  return new Promise((done, fail) => {
    window[CALLBACK] = () => { delete window[CALLBACK]; done(); };
    // 鍵が断られたとき、Google はこの名前の関数を呼ぶ
    window.gm_authFailure = () => notify('Google の地図の鍵が使えませんでした。設定 → 連携 / API key と、Google Cloud の「HTTP リファラー」の制限を確かめてください', true);
    const script = document.createElement('script');
    script.src = `https://maps.googleapis.com/maps/api/js?${new URLSearchParams({ key, callback: CALLBACK, v: 'weekly', libraries: 'places', language: 'ja' })}`;
    script.async = true;
    script.addEventListener('error', () => { script.remove(); fail(new Error('Google の地図を読み込めませんでした')); });
    document.head.append(script);
  });
}

async function load() {
  if (window.google?.maps?.Map) return window.google.maps;
  const response = await fetch('/api/maps/config');
  if (!response.ok) throw new Error('地図の設定を読めませんでした');
  const { apiKey, hasKey } = await response.json();
  if (!hasKey) return null;
  await addScript(apiKey);
  return window.google.maps;
}

let loading = null;

export function loadMaps() {
  loading ??= load().catch((error) => {
    loading = null;		// 次に開いたときに、もう一度試す
    throw error;
  });
  return loading;
}

const placed = new Map();

export function placeMap(name, box, { center, zoom }) {
  const known = placed.get(name);
  if (known) {
    box.replaceChildren(known.canvas);
    known.map.setCenter(center);
    known.map.setZoom(zoom);
    return { map: known.map, isNew: false };
  }
  const canvas = document.createElement('div');
  canvas.className = 'map-canvas';
  box.replaceChildren(canvas);
  const map = new window.google.maps.Map(canvas, { center, zoom, mapTypeControl: false, streetViewControl: false, fullscreenControl: true });
  placed.set(name, { canvas, map });
  return { map, isNew: true };
}

const spotOf = ({ coords }) => ({ lat: coords.latitude, lng: coords.longitude });

const GEOLOCATION_REASONS = { 1: '位置情報が許可されていません', 2: '位置が分かりませんでした', 3: '時間内に位置が分かりませんでした' };

export function currentPosition() {
  return new Promise((done, fail) => {
    // https か localhost でない画面では、ブラウザが位置を渡さない
    if (!navigator.geolocation) return fail(new Error('この端末かブラウザでは、現在地を使えません'));
    navigator.geolocation.getCurrentPosition((found) => done(spotOf(found)), (error) => fail(new Error(GEOLOCATION_REASONS[error.code] ?? '現在地を取れませんでした')),
      { enableHighAccuracy: true, timeout: 10_000, maximumAge: 30_000 });
  });
}

export async function knownPosition() {
  try {
    const permission = await navigator.permissions?.query({ name: 'geolocation' });
    if (permission?.state !== 'granted') return null;
    return await new Promise((done) => {
      navigator.geolocation.getCurrentPosition((found) => done(spotOf(found)), () => done(null), { enableHighAccuracy: false, timeout: 8000, maximumAge: 300_000 });
    });
  } catch {
    return null;		// 許可を調べられないブラウザでは、聞かずに済む保証が無いので取らない
  }
}
