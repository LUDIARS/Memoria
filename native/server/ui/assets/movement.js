// 点と点の間が、歩き・乗り物・止まっている、のどれかを速さで見分けて、1 日の分を足す。
// 時速 1〜5 km が歩き。歩きは 1 日 20 km まで数え、超えた分は GPS の揺れとみて乗り物に入れる
const WALK_MIN_KMH = 1;
const WALK_MAX_KMH = 5;
const MAX_WALK_M = 20_000;
const EARTH_RADIUS_M = 6_371_008;

export function metersBetween(a, b) {
  const radians = (degrees) => (degrees * Math.PI) / 180;
  const half = Math.sin(radians(b.lat - a.lat) / 2) ** 2 + Math.cos(radians(a.lat)) * Math.cos(radians(b.lat)) * Math.sin(radians(b.lon - a.lon) / 2) ** 2;
  return 2 * EARTH_RADIUS_M * Math.asin(Math.min(1, Math.sqrt(half)));
}

/** before から after までの動き。時刻が読めないか、進んでいなければ「止まっている」 */
export function movementBetween(before, after) {
  const seconds = (Date.parse(after.recorded_at) - Date.parse(before.recorded_at)) / 1000;
  if (!(seconds > 0)) return { kind: 'still', kmh: 0, meters: 0, seconds: 0 };
  const meters = metersBetween(before, after);
  const kmh = (meters / seconds) * 3.6;
  return { kind: kmh < WALK_MIN_KMH ? 'still' : kmh <= WALK_MAX_KMH ? 'walk' : 'fast', kmh, meters, seconds };
}

export const noMovement = () => ({ walkMeters: 0, walkSeconds: 0, fastMeters: 0, isCapped: false });

/** totals に 1 区間を足す */
export function addMovement(totals, { kind, meters, seconds }) {
  if (kind === 'fast') totals.fastMeters += meters;
  if (kind !== 'walk') return;
  const counted = Math.min(meters, Math.max(0, MAX_WALK_M - totals.walkMeters));
  totals.walkMeters += counted;
  totals.walkSeconds += seconds * (counted / meters);
  totals.fastMeters += meters - counted;
  if (counted < meters) totals.isCapped = true;
}

export function movementText(count, totals) {
  if (count === 0) return 'この日の点はありません';
  const kilometers = (meters) => (meters / 1000).toFixed(2);
  return `${count} 点 · 🚶 歩き ${kilometers(totals.walkMeters)} km${totals.isCapped ? ' (20 km まで)' : ''} / ${Math.round(totals.walkSeconds / 60)} 分 · 🚃 乗り物 ${kilometers(totals.fastMeters)} km`;
}
