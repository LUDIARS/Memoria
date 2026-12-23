// 地図を使う画面の JS (maps.js・place-picker.js・tracks.js・meals.js) の確かめ。ui-script.mjs が流す。Google は fake-google.mjs、位置はどれも作り物
import assert from 'node:assert/strict';

import { fakeGoogle } from './fake-google.mjs';

const TRACKS = '/ui/worklog/tracks';
const DAY = '2026-03-05';

/** 3/5 の点: 歩き (約 111 m を 2 分) → 乗り物 (約 1.1 km を 1 分) → 止まっている */
const POINTS = [[0, 35.0], [2, 35.001], [3, 35.011], [33, 35.011]];
const atMinute = (minutes) => new Date(Date.parse(`${DAY}T10:00:00`) + minutes * 60_000).toISOString();

export function seedMaps(db) {
  const add = db.prepare("INSERT INTO gps_locations (id, user_id, device_id, recorded_at, lat, lon, place_name) VALUES (?, 'me', 'd', ?, ?, 139, ?)");
  POINTS.forEach(([minutes, lat], index) => add.run(index + 1, atMinute(minutes), lat, index === 1 ? '店 <b>' : null));
  add.run(9, new Date(Date.parse(`${DAY}T10:00:00`) - 86_400_000).toISOString(), 34, null);
  db.exec("INSERT INTO app_settings (key, value) VALUES ('features.meals.auto_vision', '0'), ('tracks.show_polyline', 'true')");
  db.exec("INSERT INTO meals (id, photo_path, eaten_at, description, calories, ai_status, user_note, lat, lon) VALUES (1, '', '2026-03-05T03:00:00.000Z', 'そば', 300, 'done', '覚え書き', 35.5, 139.5)");
}

const setKey = (db, key = 'AIza-test') => db.prepare("INSERT OR REPLACE INTO app_settings (key, value) VALUES ('maps.api_key', ?)").run(key);

/** 画面を動かす前に、ブラウザの部品のうち jsdom に無いものを置く。戻り値は、偽物の様子 */
function fakeBrowser() {
  const google = fakeGoogle();
  const fakes = { google, sockets: [], loaded: [], position: { latitude: 36.1234567, longitude: 140.5 }, permission: 'prompt', loads: true };
  fakes.prepare = (window) => {
    fakes.window = window;
    window.WebSocket = class extends window.EventTarget {
      static OPEN = 1;
      constructor(address) { super(); this.address = address; this.readyState = 0; fakes.sockets.push(this); }
      open() { this.readyState = 1; this.dispatchEvent(new window.Event('open')); }
      close() { this.readyState = 3; this.dispatchEvent(new window.Event('close')); }
      send(message) { this.dispatchEvent(new window.MessageEvent('message', { data: typeof message === 'string' ? message : JSON.stringify(message) })); }
    };
    const { append } = window.document.head;
    window.document.head.append = function (...nodes) {
      const [script] = nodes;
      if (script.tagName !== 'SCRIPT') return append.apply(this, nodes);
      fakes.loaded.push(new URL(script.src));
      return setTimeout(() => {
        if (!fakes.loads) return script.dispatchEvent(new window.Event('error'));
        window.google = { maps: google.maps };
        return window[new URL(script.src).searchParams.get('callback')]();
      });
    };
    Object.defineProperty(window.navigator, 'geolocation', { value: { getCurrentPosition: (done, fail) => (fakes.position ? done({ coords: fakes.position }) : fail({ code: 1 })) } });
    Object.defineProperty(window.navigator, 'permissions', { value: { query: async () => ({ state: fakes.permission }) } });
    // 選んだファイルを欄へ入れる口。jsdom の FileList は外から作れないので、欄の値を差し替える
    const chosen = new WeakMap();
    const own = Object.getOwnPropertyDescriptor(window.HTMLInputElement.prototype, 'files');
    Object.defineProperty(window.HTMLInputElement.prototype, 'files', { configurable: true, get() { return chosen.get(this) ?? own.get.call(this); }, set(files) { chosen.set(this, files); } });
    window.DataTransfer = class { files = []; items = { add: (file) => this.files.push(file) }; };
    const { FormData } = window;
    window.FormData = class extends FormData {
      constructor(form, submitter) {
        super(form, submitter);
        for (const field of form?.querySelectorAll('input[type="file"][name]') ?? []) if (chosen.has(field)) { this.delete(field.name); for (const file of chosen.get(field)) this.append(field.name, file, file.name); }
      }
    };
    window.File.prototype.arrayBuffer ??= function () {
      return new Promise((done) => { const reader = new window.FileReader(); reader.onload = () => done(reader.result); reader.readAsArrayBuffer(this); });
    };
    window.URL.createObjectURL = (file) => `blob:${file.name}`;
    window.URL.revokeObjectURL = () => {};
  };
  return fakes;
}

const type = (page, selector, value) => {
  page.$(selector).value = value;
  page.$(selector).dispatchEvent(new page.window.Event('input', { bubbles: true }));
};
const count = (db, table) => db.prepare(`SELECT COUNT(*) AS c FROM ${table}`).get().c;

export const MAP_CHECKS = ({ until, wait }) => ({
  '軌跡: 点を速さで色分けして描き、線でつなぎ、全部が見える広さにする': async (open, db) => {
    setKey(db);
    const fakes = fakeBrowser();
    const page = await open(`${TRACKS}?date=${DAY}`, fakes.prepare);
    await until(() => fakes.google.dots().length === 4, '4 点を描く');
    const { google, loaded } = fakes;
    assert.equal(loaded.length, 1);
    assert.equal(loaded[0].origin + loaded[0].pathname, 'https://maps.googleapis.com/maps/api/js');
    assert.equal(loaded[0].searchParams.get('key'), 'AIza-test');
    assert.deepEqual(google.dots().map((dot) => dot.icon.fillColor), ['#9ca3af', '#10b981', '#3b82f6', '#9ca3af']);
    assert.match(google.dots()[1].title, /歩き \(3\.3 km\/h\) — 店 <b>$/);
    assert.deepEqual(google.lines().map((line) => [line.strokeColor, Boolean(line.icons)]), [['#10b981', false], ['#3b82f6', true], ['#9ca3af', false]]);
    assert.deepEqual(google.markers().filter((marker) => marker.zIndex === 10).map((marker) => [marker.title, marker.position.lat]), [['始まり', 35], ['最後', 35.011]]);
    assert.equal(google.seen.maps[0].fitted.length, 4);
    assert.equal(page.$('[data-stats]').textContent, '4 点 · 🚶 歩き 0.11 km / 2 分 · 🚃 乗り物 1.11 km');
    // 日付を変えても地図は作り直さない (作るたびに料金の対象になる)
    page.click('.day-bar a[title="前日"]');
    await until(() => google.dots().length === 1, '前の日の 1 点になる');
    assert.equal(google.seen.maps.length, 1);
    assert.match(page.window.location.search, /date=2026-03-04/);
    assert.equal(google.seen.maps[0].center.lat, 34);
    // 記録の行を押すと、そこへ動く
    page.click('.fix[data-lat="35.001"]');
    assert.deepEqual([google.seen.maps[0].center, google.seen.maps[0].zoom], [{ lat: 35.001, lng: 139 }, 17]);
  },
  '軌跡: 届いた点をすぐ描き、一覧も取り直す。切れたらつなぎ直して、間の点を拾う': async (open, db) => {
    setKey(db);
    db.exec("UPDATE app_settings SET value = 'false' WHERE key = 'tracks.show_polyline'");
    const fakes = fakeBrowser();
    const page = await open(`${TRACKS}?date=${DAY}`, fakes.prepare);
    const { google, sockets } = fakes;
    await until(() => google.dots().length === 4, '4 点を描く');
    assert.equal(google.lines().length, 0);
    assert.equal(new URL(sockets[0].address).pathname, '/ws/locations');
    sockets[0].open();
    assert.equal(page.$('#track-live').dataset.live, 'open');
    const insert = db.prepare("INSERT INTO gps_locations (id, user_id, device_id, recorded_at, lat, lon) VALUES (?, 'me', '新しい端末', ?, ?, 139)");
    const arrive = (id, minutes, lat) => { insert.run(id, atMinute(minutes), lat); return { type: 'location', point: { id, recorded_at: atMinute(minutes), lat, lon: 139 } }; };
    const point = arrive(20, 35, 35.012);
    sockets[0].send('壊れた');
    sockets[0].send({ type: 'hello' });
    sockets[0].send(point);
    sockets[0].send(point);
    assert.deepEqual([google.dots().length, google.seen.maps[0].center.lat, google.markers().find((marker) => marker.title === '最後').position.lat], [5, 35.012, 35.012]);
    assert.match(page.$('[data-stats]').textContent, /^5 点 · 🚶 歩き 0\.22 km \/ 4 分/);
    sockets[0].send({ type: 'location.resolved', id: 20, place_name: '後から <分かった>', place_address: null });
    assert.match(google.dots().at(-1).title, /— 後から <分かった>$/);
    await until(() => page.$('#track-recent').textContent.includes('新しい端末'), '一覧に出る');
    assert.equal(page.$('#track-recent').dataset.refresh, '');
    sockets[0].send(arrive(21, 1, 35.0005));		// 溜めてあった、前の時刻の点
    assert.deepEqual(google.dots().map((dot) => dot.position.lat), [35, 35.0005, 35.001, 35.011, 35.011, 35.012]);
    const other = page.$('[data-stats]').textContent;
    sockets[0].send(arrive(22, 24 * 60, 35.5));
    assert.equal(page.$('[data-stats]').textContent, other, '別の日の点は、この日に足さない');
    await until(() => page.$('#track-days').textContent.includes('2026/3/6'), '記録のある日が増える');
    insert.run(23, atMinute(40), 35.013);
    sockets[0].close();
    assert.equal(page.$('#track-live').dataset.live, 'closed');
    await until(() => sockets.length === 2, 'つなぎ直す');
    sockets[1].open();
    await until(() => google.dots().length === 7, '切れていた間の点も描く');
  },
  '軌跡: 鍵が無ければ Google へ行かず、距離だけを出す。読めなければ、わけを出す': async (open, db) => {
    const fakes = fakeBrowser();
    const page = await open(`${TRACKS}?date=${DAY}`, fakes.prepare);
    await until(() => page.$('[data-stats]').textContent.startsWith('4 点'), '距離が出る');
    await wait(50);
    assert.deepEqual([fakes.loaded.length, page.$('#track-map')], [0, null]);
    assert.match(page.$('#screen').textContent, /地図の鍵/);
    setKey(db);
    const broken = fakeBrowser();
    broken.loads = false;
    const failing = await open(`${TRACKS}?date=${DAY}`, broken.prepare);
    await until(() => failing.$('#track-map .failure'), 'わけが出る');
    assert.match(failing.$('#track-map .failure').textContent, /読み込めませんでした/);
    assert.match(failing.$('[data-stats]').textContent, /^4 点/);
    failing.window.gm_authFailure();
    assert.match(failing.$('.notice.warning').textContent, /鍵が使えませんでした/);
  },
  '軌跡: 記録が 1 つも無ければ、許可のある時だけ現在地を真ん中にする': async (open, db) => {
    setKey(db);
    db.exec('DELETE FROM gps_locations');
    const asking = fakeBrowser();
    await open(TRACKS, asking.prepare);
    await until(() => asking.google.seen.maps.length === 1, '地図が出る');
    await wait(50);
    assert.equal(asking.google.seen.maps[0].center.lat, 35.681);
    const allowed = fakeBrowser();
    allowed.permission = 'granted';
    await open(TRACKS, allowed.prepare);
    await until(() => allowed.google.seen.maps[0]?.center.lat === 36.1234567, '現在地になる');
  },
  '場所の欄: 地図を押す・ピンを動かす・検索・近くの名前・現在地・クリア': async (open, db) => {
    setKey(db);
    const fakes = fakeBrowser();
    const page = await open('/ui/meals', fakes.prepare);
    const { google } = fakes;
    const values = () => [page.$('#popup [name="lat"]').value, page.$('#popup [name="lon"]').value];
    page.click('a[href="/ui/meals/1/edit"]');
    await until(() => page.$('#popup [data-place]'), '窓が開く');
    assert.equal(fakes.loaded.length, 0, '地図を開くまで Google へ行かない');
    const openMap = () => { page.$('#popup [data-map-box]').open = true; page.$('#popup [data-map-box]').dispatchEvent(new page.window.Event('toggle')); };
    openMap();
    await until(() => google.pins().length === 1, 'ピンが出る');
    assert.deepEqual(google.pins()[0].position, { lat: 35.5, lng: 139.5 });
    google.seen.maps[0].fire('click', { lat: 1.23456789, lng: 2 });
    assert.deepEqual([values(), google.pins()[0].position.lat], [['1.234568', '2.000000'], 1.234568]);
    assert.equal(page.$('#popup [data-link] a').href, 'https://www.google.com/maps?q=1.234568,2');
    google.pins()[0].fire('dragend', { lat: 3, lng: 4 });
    assert.deepEqual(values(), ['3.000000', '4.000000']);
    type(page, '#popup [name="lat"]', '5');
    assert.equal(google.seen.maps[0].center.lat, 5);

    const picked = [];
    page.$('#popup').addEventListener('place-picked', (event) => picked.push(event.detail));
    google.seen.results = [{ name: '店 <img src=x>', formatted_address: '住所', place_id: 'p1', lat: 6, lng: 7 }];
    page.$('#popup [data-search]').value = 'そば';
    page.$('#popup [data-search]').dispatchEvent(new page.window.KeyboardEvent('keydown', { key: 'Enter', bubbles: true, cancelable: true }));
    assert.equal(google.seen.searches[0].query, 'そば');
    page.click('#popup [data-results] button');
    assert.deepEqual([values(), page.$('#popup [name="user_note"]').value], [['6.000000', '7.000000'], '店 <img src=x>\n覚え書き']);
    assert.deepEqual(picked, [{ lat: 6, lng: 7, name: '店 <img src=x>', placeId: 'p1' }]);
    assert.equal(page.$('#popup [data-results] img'), null);
    google.seen.results = [{ name: '隣の店', vicinity: '近く', lat: 8, lng: 9 }];
    page.click('#popup [data-nearby]');
    page.click('#popup [data-nearby-results] button');
    assert.deepEqual([values()[0], page.$('#popup [name="user_note"]').value.split('\n')[0]], ['6.000000', '隣の店']);
    google.seen.status = 'REQUEST_DENIED';
    page.click('#popup [data-nearby]');
    assert.match(page.$('#popup [data-nearby-results]').textContent, /探せませんでした \(REQUEST_DENIED\)/);

    page.click('#popup [data-here]');
    await until(() => values()[0] === '36.123457', '現在地が入る');
    fakes.position = null;
    page.click('#popup [data-here]');
    await until(() => page.$('.notice.warning'), '断られたわけが出る');
    assert.match(page.$('.notice').textContent, /許可されていません/);
    page.click('#popup [data-clear]');
    assert.deepEqual([values(), google.pins().length, page.$('#popup [data-link] a')], [['', ''], 0, null]);

    // 閉じてもう一度開いても、同じ地図を使う
    page.click('#popup [data-dismiss]');
    page.click('a[href="/ui/meals/new/manual"]');
    await until(() => page.$('#popup [action$="/new/manual"]'), '登録の窓が開く');
    openMap();
    await until(() => page.$('#popup .map-canvas'), '地図が移る');
    google.seen.maps[0].fire('click', { lat: 10, lng: 11 });
    assert.deepEqual([values(), google.seen.maps.length, fakes.loaded.length], [['10.000000', '11.000000'], 1, 1]);
  },
  '食事: 選んだ写真を 1 枚ずつ確かめて登録する。飛ばす・やめるもできる': async (open, db) => {
    const fakes = fakeBrowser();
    const page = await open('/ui/meals', fakes.prepare);
    const { window } = page;
    const choose = (...names) => {
      const input = page.$('input[data-photos]');
      input.files = names.map((name) => new window.File(['絵'], name, { type: name.endsWith('.txt') ? 'text/plain' : 'image/png' }));
      input.dispatchEvent(new window.Event('change', { bubbles: true }));
    };
    const showing = (name) => until(() => page.$('#popup [data-preview]')?.getAttribute('src') === `blob:${name}`, `${name} の窓が出る`);
    choose('1.png', 'x.txt', '2.png', '3.png');
    await showing('1.png');
    assert.match(page.$('.notice.warning').textContent, /1 個は/);
    assert.deepEqual([page.$('#popup [data-progress]').textContent, page.$('#popup [data-choose]').hidden, page.$('#popup [data-skip]').hidden], ['1 / 3 枚目', true, false]);
    page.$('#popup [name="description"]').value = '一枚目';
    page.$('#popup form').requestSubmit();
    await showing('2.png');
    assert.match(page.$('#meal-list').textContent, /一枚目/);
    page.click('#popup [data-skip]');
    await showing('3.png');
    assert.deepEqual([page.$('#popup [data-progress]').textContent, page.$('#popup [data-skip]').hidden], ['3 / 3 枚目', true]);
    page.$('#popup form').requestSubmit();
    await until(() => page.$('#popup').hidden && page.all('.meal').length === 3, '3 枚になる');
    assert.equal(count(db, 'meals'), 3);
    assert.equal(page.window.location.pathname, '/ui/meals');

    choose('4.png', '5.png');
    await showing('4.png');
    page.click('#popup [data-dismiss]');
    assert.equal(page.$('#popup').hidden, true);
    // やめたあとに別の窓で保存しても、残りの写真は出てこない
    page.click('a[href="/ui/meals/1/edit"]');
    await until(() => page.$('#popup [action$="/1/save"]'), '編集の窓が開く');
    page.$('#popup [name="description"]').value = 'うどん';
    page.$('#popup form').requestSubmit();
    await until(() => page.$('#meal-1').textContent.includes('うどん'), '札が新しくなる');
    await wait(100);
    assert.deepEqual([page.$('#popup').hidden, count(db, 'meals')], [true, 3]);
  },
});
