// 駅の一覧の取り込み。起動の 10 秒後から、都道府県と路線を 0.4 秒おきに聞くので、30 秒ほどかかる
import { startMaps } from '../lib/fake-maps.mjs';

const station = (name, line, more = {}) => ({ name, line, prefecture: '東京都', x: 139.7, y: 35.6, postal: '1000001', prev: '前', next: '次', ...more });
const LINES = {
  北海道: ['函館本線', 'はやぶさ/一部 & 100%'], 青森県: ['函館本線', '津軽線'], 岩手県: { status: 500, text: 'だめ' }, 宮城県: { text: '{"resp' }, 秋田県: { response: { error: 'なし' } }, 山形県: null, 福島県: [],
  沖縄県: ['ゆいレール', '壊れた線', '断られた線', '途中で壊れる線', '空の線', '終わりの線'],
};
const STATIONS = {
  函館本線: [station('函館', '函館本線', { prev: null }), station('五稜郭', '函館本線', { prefecture: '北海道', next: '' }), station('函館', '函館本線', { x: 1 }), station('同じ名前', '別の路線')],
  'はやぶさ/一部 & 100%': [station('盛岡', 'はやぶさ', { postal: null }), { name: '県なし', line: 'はやぶさ', x: 1, y: 2 }, { name: '県なし', line: 'はやぶさ', x: 3, y: 4 }],
  津軽線: [station('', '津軽線'), station('路線なし', ''), station('座標が文字', '津軽線', { x: '139' }), station('座標なし', '津軽線', { y: null }), station('蟹田', '津軽線', { prev: undefined, x: 140, y: 41 })],
  ゆいレール: [station('首里', 'ゆいレール', { prefecture: '沖縄県', x: 127.7, y: 26.2, prev: 0 })],
  壊れた線: { text: '<html>' }, 断られた線: { status: 429, text: '' }, 途中で壊れる線: [station('入らない', '途中で壊れる線'), station('入れられない', '途中で壊れる線', { postal: { a: 1 } })], 空の線: undefined,
  終わりの線: [station('終わり', '終わりの線')],
};

const wrap = (key, value) => (Array.isArray(value) ? { response: { [key]: value } } : value);

export const setup = async () => {
  const maps = await startMaps(({ query }) => (query.get('method') === 'getLines' ? wrap('line', LINES[query.get('prefecture')] ?? []) : wrap('station', STATIONS[query.get('line')] ?? [])));
  return {
    ...maps,
    requests: [{ path: `/api/transit/stations/local?q=${encodeURIComponent('終わり')}`, note: '取り込みが終わるまで待つ', until: (body) => body.items.length > 0, patience: 90_000 }, { path: '/api/transit/stations/local?q=%E5%87%BD&lat=35&lon=139', rewrite: (json) => json.replace(/("distance_m":\d+\.\d{6})\d*/g, '$1') }],
  };
};

/** 1 駅でもあれば、取りに行かない */
export const variants = [{
  name: 'already',
  setup: async () => {
    const maps = await startMaps(() => ({}));
    let deadline = 0;
    return {
      ...maps,
      seed: (db) => db.exec("INSERT INTO stations (name, line, lat, lon) VALUES ('終わり', 'x', 1, 2)"),
      requests: [{ path: '/api/transit/config', note: '取り込みの始まる時刻を過ぎるまで', until: () => { deadline ||= Date.now() + 11_000; return Date.now() > deadline; } }],
      check: () => (maps.count() > 0 ? [`${maps.count()} 個の要求が届いた`] : []),
    };
  },
}];
