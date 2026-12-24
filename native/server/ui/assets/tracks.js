// ログ > 軌跡。1 日の点を地図に描き、/ws/locations で届いた点をその場で足す
import { enhance, notify, openPart } from './ui.js';
import { TOKYO_STATION, knownPosition, loadMaps, placeMap } from './maps.js';
import { movementText } from './movement.js';
import { startDrawing } from './track-drawing.js';

const RECONNECT_MS = 3000;
const LIVE_TEXTS = { open: '● 今日の画面なら、届いた点をすぐ描きます', waiting: '○ つないでいます…', closed: '○ 切れました。つなぎ直します…' };

let maps = null;
let map = null;
let points = [];
let drawing = startDrawing({ maps, map, decimateMeters: 0, hasLines: false });

const dayElement = () => document.getElementById('track-day');
const failed = (error) => { if (error.name !== 'AbortError') notify(error.message, true); };

function writeTotals() {
  const line = dayElement()?.querySelector('[data-stats]');
  if (line) line.textContent = movementText(points.length, drawing.totals());
}

function drawAll() {
  const day = dayElement();
  drawing.clear();
  drawing = startDrawing({ maps, map, decimateMeters: Number(day.dataset.decimate) || 0, hasLines: day.dataset.line === 'true' });
  for (const point of points) drawing.add(point);
  writeTotals();
}

async function loadDay() {
  const day = dayElement();
  if (!day) return;
  const response = await fetch(`/api/locations?date=${encodeURIComponent(day.dataset.date)}`);
  if (!response.ok) throw new Error('この日の点を読めませんでした');
  const found = await response.json();
  if (!day.isConnected) return;		// 待つ間に、別の日へ変わった
  points = found.points ?? [];
  drawAll();
  drawing.fit();
}

// 日付を変えると、この要素だけが差し替わる
enhance('#track-day', () => loadDay().catch((error) => {
  const line = dayElement()?.querySelector('[data-stats]');
  if (line) line.textContent = error.message;
}));

async function showMap(box) {
  const loaded = await loadMaps();
  if (!loaded || !box.isConnected) return;
  maps = loaded;
  const last = box.dataset.lat === '' ? null : { lat: Number(box.dataset.lat), lng: Number(box.dataset.lon) };
  map = placeMap('tracks', box, { center: last ?? TOKYO_STATION, zoom: last ? 15 : 12 }).map;
  drawAll();
  drawing.fit();
  if (last || points.length > 0) return;
  const here = await knownPosition();
  if (!here || points.length > 0) return;
  map.setCenter(here);
  map.setZoom(15);
}

enhance('#track-map', (box) => showMap(box).catch((error) => {
  const line = document.createElement('p');
  line.className = 'failure';
  line.textContent = `${error.message}。点の数と距離は、下の記録から計算しています`;
  box.replaceChildren(line);
}));

// ── 届いた点 ───────────────────────────────────────────────

/** ui.js の取り直しを 1 回だけ頼む。新しい中身には間隔が書いていないので、そこで止まる */
function refreshOnce(id) {
  const part = document.getElementById(id);
  if (part) part.dataset.refresh = '0';
}

function dayOf(point) {
  const at = new Date(point.recorded_at);
  if (Number.isNaN(at.getTime())) return '';
  return [String(at.getFullYear()), String(at.getMonth() + 1).padStart(2, '0'), String(at.getDate()).padStart(2, '0')].join('-');
}

function receive(point) {
  refreshOnce('track-recent');
  if (dayOf(point) !== dayElement()?.dataset.date) {
    refreshOnce('track-days');
    return;
  }
  if (points.some((known) => known.id === point.id)) return;
  const isLate = points.length > 0 && Date.parse(point.recorded_at) < Date.parse(points.at(-1).recorded_at);
  points.push(point);
  if (isLate) {		// 電波の無い間に溜めた点が、後から届いた
    points.sort((a, b) => Date.parse(a.recorded_at) - Date.parse(b.recorded_at));
    drawAll();
    return;
  }
  drawing.add(point);
  writeTotals();
  if (!map) return;
  map.panTo({ lat: point.lat, lng: point.lon });
  if ((map.getZoom() ?? 0) < 14) map.setZoom(15);
}

function nameArrived({ id, place_name: name, place_address: address }) {
  refreshOnce('track-recent');
  const known = points.find((point) => point.id === id);
  if (known) Object.assign(known, { place_name: name, place_address: address });
  drawing.name(id, name || address);
}

function showLive(state) {
  const line = document.getElementById('track-live');
  if (!line) return;
  line.dataset.live = state;
  line.textContent = LIVE_TEXTS[state];
}

let socket = null;
let hasBeenOpen = false;

function connect() {
  if (socket || document.hidden || !dayElement()) return;
  socket = new WebSocket(`${location.protocol === 'https:' ? 'wss:' : 'ws:'}//${location.host}/ws/locations`);
  socket.addEventListener('open', () => {
    showLive('open');
    if (hasBeenOpen) {		// 切れていた間の点を拾う
      loadDay().catch(failed);
      refreshOnce('track-recent');
    }
    hasBeenOpen = true;
  });
  socket.addEventListener('close', () => {
    socket = null;
    showLive('closed');
    setTimeout(connect, RECONNECT_MS);
  });
  socket.addEventListener('message', (event) => {
    let message;
    try {
      message = JSON.parse(event.data);
    } catch {
      return;		// 読めないものは、次の取り直しに任せる
    }
    if (message.type === 'location' && message.point) receive(message.point);
    else if (message.type === 'location.resolved') nameArrived(message);
  });
}

enhance('#track-live', () => { if (socket?.readyState === WebSocket.OPEN) showLive('open'); connect(); });
document.addEventListener('visibilitychange', () => { if (!document.hidden) connect(); });

// ── 小さなボタン ─────────────────────────────────────────────

document.addEventListener('click', (event) => {
  if (event.target.closest('a')) return;
  const fix = event.target.closest('.fix');
  if (fix && map) {
    map.panTo({ lat: Number(fix.dataset.lat), lng: Number(fix.dataset.lon) });
    if ((map.getZoom() ?? 0) < 16) map.setZoom(17);
    document.getElementById('track-map').scrollIntoView?.({ block: 'nearest' });
    return;
  }
  const copy = event.target.closest('[data-copy]');
  if (copy) navigator.clipboard?.writeText(copy.dataset.copy).then(() => notify('コピーしました'), () => notify('コピーできませんでした。鍵を選んで写してください', true));
  if (event.target.closest('[data-again]')) openPart('/ui/worklog/tracks/connection', ['track-connection'], { push: false }).catch(failed);
});
