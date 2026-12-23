// 1 日の点を Google の地図に描く。はじめの描画も、届いた点を足すのも、同じ add を通る
import { addMovement, metersBetween, movementBetween, noMovement } from './movement.js';

const COLORS = {
  walk: { fill: '#10b981', edge: '#065f46', width: 4, opacity: 0.85, layer: 3 },
  fast: { fill: '#3b82f6', edge: '#1e3a8a', width: 3, opacity: 0.85, layer: 2 },
  still: { fill: '#9ca3af', edge: '#374151', width: 2, opacity: 0.35, layer: 1 },
};
const START = { fill: '#10b981', edge: '#065f46' };
const END = { fill: '#ef4444', edge: '#7f1d1d' };
const NAMES = { walk: '歩き', fast: '乗り物', still: '止まっている' };
// 乗り物は、破線にして歩きと分ける
const DASHES = [{ icon: { path: 'M 0,-1 0,1', strokeOpacity: 1, scale: 3 }, offset: '0', repeat: '12px' }];

const spotOf = (point) => ({ lat: point.lat, lng: point.lon });

function titleOf(point, movement) {
  const at = new Date(point.recorded_at);
  const time = Number.isNaN(at.getTime()) ? '' : `${at.toLocaleTimeString('ja-JP')} `;
  const speed = movement.kmh > 0 ? ` (${movement.kmh.toFixed(1)} km/h)` : '';
  return `${time}${NAMES[movement.kind]}${speed}`;
}

/**
 * maps と map は、鍵が無ければ null (描かずに、距離だけを数える)。
 * decimateMeters より近い点は飛ばす。hasLines なら、点の間を線でつなぐ
 */
export function startDrawing({ maps, map, decimateMeters, hasLines }) {
  let drawn = [];
  let kept = [];
  let ends = [];
  const markers = new Map();
  let totals = noMovement();

  const circle = ({ fill, edge }, scale, opacity, width) => ({ path: maps.SymbolPath.CIRCLE, scale, fillColor: fill, fillOpacity: opacity, strokeColor: edge, strokeWeight: width });
  const show = (made) => { drawn.push(made); return made; };

  function drawEnds() {
    const big = (point, title, colors) => show(new maps.Marker({ position: spotOf(point), map, title, icon: circle(colors, 7, 1, 2), zIndex: 10 }));
    if (kept.length === 1) ends = [big(kept[0], '始まり', START)];
    else if (ends.length < 2) ends.push(big(kept.at(-1), '最後', END));
    else ends[1].setPosition(spotOf(kept.at(-1)));
  }

  function drawPoint(point, before, movement) {
    const colors = COLORS[movement.kind];
    const title = titleOf(point, movement);
    const place = point.place_name || point.place_address;
    const marker = show(new maps.Marker({ position: spotOf(point), map, title: place ? `${title} — ${place}` : title, icon: circle(colors, 3, 0.9, 1), zIndex: 5 }));
    markers.set(point.id, { marker, title });
    if (!hasLines || !before) return;
    show(new maps.Polyline({
      path: [spotOf(before), spotOf(point)], geodesic: true, map, strokeColor: colors.fill, strokeOpacity: colors.opacity, strokeWeight: colors.width, zIndex: colors.layer,
      ...movement.kind === 'fast' && { icons: DASHES },
    }));
  }

  function add(point) {
    const before = kept.at(-1);
    if (before && decimateMeters > 0 && metersBetween(before, point) < decimateMeters) return;
    const movement = before ? movementBetween(before, point) : { kind: 'still', kmh: 0, meters: 0, seconds: 0 };
    kept.push(point);
    addMovement(totals, movement);
    if (!map) return;
    drawPoint(point, before, movement);
    drawEnds();
  }

  return {
    add,
    clear() {
      for (const made of drawn) made.setMap(null);
      drawn = [];
      kept = [];
      ends = [];
      markers.clear();
      totals = noMovement();
    },
    /** 全部の点が見える広さにする */
    fit() {
      if (!map || kept.length === 0) return;
      if (kept.length === 1) {
        map.setCenter(spotOf(kept[0]));
        if ((map.getZoom() ?? 0) < 14) map.setZoom(15);
        return;
      }
      const bounds = new maps.LatLngBounds();
      for (const point of kept) bounds.extend(spotOf(point));
      map.fitBounds(bounds, 60);
    },
    /** 場所の名前が後から分かったとき */
    name(id, place) {
      const known = markers.get(id);
      if (known && place) known.marker.setTitle(`${known.title} — ${place}`);
    },
    totals: () => totals,
  };
}
