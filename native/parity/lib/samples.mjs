// 見比べの種を作る小さな道具。両方の本体に同じものを渡すので、乱数は決まった並びにする
const DAY_MS = 86_400_000;

/** 決まった並びの乱数 (mulberry32)。int(n) は 0〜n-1 */
export function makeRandom(seed) {
  let state = seed;
  const next = () => {
    state = (state + 0x6d2b79f5) | 0;
    let t = Math.imul(state ^ (state >>> 15), 1 | state);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 2 ** 32;
  };
  const int = (n) => Math.floor(next() * n);
  return { next, int, pick: (list) => list[int(list.length)] };
}

export const sqlTime = (ms) => new Date(ms).toISOString().slice(0, 19).replace('T', ' ');

/** 今から days 日前。「n 日前から」の境目ちょうどに置くと、2 つの本体の動いた時刻の差で結果が割れるので、境目の前後は避ける */
export function daysAgo(days, now = Date.now()) {
  const margin = 10 / 1440;
  const part = days - Math.floor(days);
  const safe = part < margin ? days + margin : part > 1 - margin ? days - margin : days;
  return now - safe * DAY_MS;
}

/** 同じ場面を、別の時間帯でもう一度 (既定は Asia/Tokyo) */
export const inUtc = (suite) => ({ ...suite, name: 'utc', env: { ...suite.env, TZ: 'UTC' } });
