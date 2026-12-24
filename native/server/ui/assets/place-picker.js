// 場所を直す欄 (ui/maps/place_fields.hpp)。緯度と経度の欄を、現在地・地図・名前での検索から埋める。
// 店や施設を選ぶと、data-place に書いた名前の欄へその名前を入れ、欄のまわりで 'place-picked' ({ lat, lng, name, placeId }) を起こす。
// 現在地を入れたときは 'position-found' ({ lat, lng })
import { enhance, notify } from './ui.js';
import { TOKYO_STATION, currentPosition, loadMaps, placeMap } from './maps.js';

const DIGITS = 6;
const FAR_ZOOM = 12;
const NEAR_ZOOM = 16;
const SEARCH_RADIUS_M = 50_000;
const MAX_FOUND = 8;
const MAX_NEARBY = 6;

/** 地図は 1 枚を使い回すので、押した場所とピンは、いま地図を出している欄へ伝える */
let active = null;
let marker = null;

const failed = (error) => notify(error.message, true);
const spotOf = (point) => ({ lat: point.lat(), lng: point.lng() });

function movePin(maps, map, spot) {
  if (!spot) {
    marker?.setMap(null);
    return;
  }
  if (!marker) {
    marker = new maps.Marker({ position: spot, map, draggable: true });
    marker.addListener('dragend', (event) => active?.choose(spotOf(event.latLng)));
    return;
  }
  marker.setPosition(spot);
  marker.setMap(map);
}

/** textarea なら先頭に書き足し、ほかの欄は置き換える */
function writeName(box, name) {
  const field = box.dataset.place && box.closest('form')?.elements[box.dataset.place];
  if (!field || !name) return;
  if (field.tagName !== 'TEXTAREA') field.value = name;
  else if (!field.value.includes(name)) field.value = field.value.trim() ? `${name}\n${field.value.trim()}` : name;
}

function showFound(list, places, pick) {
  list.replaceChildren(...places.map((place) => {
    const button = document.createElement('button');
    button.type = 'button';
    button.className = 'ghost';
    const name = document.createElement('b');
    name.textContent = place.name || '(名前なし)';
    const address = document.createElement('small');
    address.textContent = place.formatted_address || place.vicinity || '';
    button.append(name, address);
    button.addEventListener('click', () => pick(place));
    const item = document.createElement('li');
    item.append(button);
    return item;
  }));
  list.hidden = false;
}

function showWord(list, text) {
  const item = document.createElement('li');
  item.className = 'muted';
  item.textContent = text;
  list.replaceChildren(item);
  list.hidden = false;
}

enhance('[data-place]', (box) => {
  const [lat, lon, link] = ['[data-lat]', '[data-lon]', '[data-link]'].map((selector) => box.querySelector(selector));
  const mapBox = box.querySelector('[data-map-box]');
  let maps = null;
  let map = null;
  let places = null;

  const written = () => (lat.value.trim() !== '' && lon.value.trim() !== '' && Number.isFinite(Number(lat.value)) && Number.isFinite(Number(lon.value)) ? { lat: Number(lat.value), lng: Number(lon.value) } : null);

  function changed({ isCentered = false } = {}) {
    const spot = written();
    link.replaceChildren();
    if (spot) {
      const opened = document.createElement('a');
      opened.href = `https://www.google.com/maps?q=${spot.lat},${spot.lng}`;
      opened.target = '_blank';
      opened.rel = 'noopener noreferrer';
      opened.textContent = '↗ Google マップで開く';
      link.append(opened);
    }
    if (!map || active !== picker) return;
    movePin(maps, map, spot);
    if (spot && isCentered) map.panTo(spot);
  }

  const picker = {
    choose(spot, { isCentered = false } = {}) {
      lat.value = spot.lat.toFixed(DIGITS);
      lon.value = spot.lng.toFixed(DIGITS);
      changed({ isCentered });
    },
  };

  function pickPlace(place, list, { moves }) {
    const point = place.geometry?.location;
    if (moves && point) picker.choose(spotOf(point), { isCentered: true });
    writeName(box, place.name);
    list.hidden = true;
    box.dispatchEvent(new CustomEvent('place-picked', { bubbles: true, detail: { ...written(), name: place.name ?? '', placeId: place.place_id ?? null } }));
  }

  for (const field of [lat, lon]) field.addEventListener('input', () => changed({ isCentered: true }));
  box.querySelector('[data-here]').addEventListener('click', () => currentPosition().then((spot) => {
    picker.choose(spot, { isCentered: true });
    box.dispatchEvent(new CustomEvent('position-found', { bubbles: true, detail: spot }));
  }).catch(failed));
  box.querySelector('[data-clear]').addEventListener('click', () => {
    lat.value = '';
    lon.value = '';
    changed();
  });
  if (!mapBox) return;

  async function openMap() {
    maps = await loadMaps();
    if (!maps || !box.isConnected) return;
    const spot = written();
    const { map: found, isNew } = placeMap('place-picker', box.querySelector('[data-map]'), { center: spot ?? TOKYO_STATION, zoom: spot ? NEAR_ZOOM : FAR_ZOOM });
    map = found;
    active = picker;
    if (isNew) map.addListener('click', (event) => active?.choose(spotOf(event.latLng)));
    movePin(maps, map, spot);
    // 新しく作った鍵では、店を探す所だけ使えないことがある
    places = maps.places?.PlacesService ? new maps.places.PlacesService(map) : null;
    for (const button of box.querySelectorAll('[data-find], [data-search], [data-nearby]')) button.hidden = !places;
  }

  mapBox.addEventListener('toggle', () => {
    if (mapBox.open && !map) openMap().catch(failed);
  });

  /** PlacesService の答え。無ければ、わけを一覧の場所に出す */
  function answer(list, limit, options) {
    return (found, status) => {
      const { OK, ZERO_RESULTS } = maps.places.PlacesServiceStatus;
      if (status === OK && found?.length) showFound(list, found.slice(0, limit), (place) => pickPlace(place, list, options));
      else showWord(list, status === ZERO_RESULTS || status === OK ? '当てはまる場所はありませんでした' : `探せませんでした (${status})`);
    };
  }

  const search = box.querySelector('[data-search]');
  function find() {
    const words = search.value.trim();
    const list = box.querySelector('[data-results]');
    list.hidden = true;
    if (!words || !places) return;
    showWord(list, '探しています…');
    places.textSearch({ query: words, location: map.getCenter(), radius: SEARCH_RADIUS_M }, answer(list, MAX_FOUND, { moves: true }));
  }
  box.querySelector('[data-find]').addEventListener('click', find);
  search.addEventListener('keydown', (event) => {
    if (event.key !== 'Enter' || event.isComposing) return;
    event.preventDefault();		// 食事のフォームを送ってしまわない
    find();
  });
  search.addEventListener('input', (event) => event.stopPropagation());

  box.querySelector('[data-nearby]').addEventListener('click', () => {
    const list = box.querySelector('[data-nearby-results]');
    const spot = written();
    if (!spot) return showWord(list, '先に、地図を押して場所を決めてください');
    showWord(list, '探しています…');
    // 選んだ場所はそのままで、名前だけを使う
    places.nearbySearch({ location: spot, rankBy: maps.places.RankBy.DISTANCE }, answer(list, MAX_NEARBY, { moves: false }));
  });
});
