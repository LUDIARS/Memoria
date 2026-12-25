// 本物のブラウザでしか分からない動き: Origin の付き方・部分の差し替え・確かめの窓・Service Worker・manifest・地図の CSP。browser.mjs が流す。
// 種は shots/bookmarks.mjs と map-checks.mjs。1 つずつ新しいページで動き、書き換える行は互いに別
import assert from 'node:assert/strict';
import { writeFileSync } from 'node:fs';
import { join } from 'node:path';

import { fakeGoogle } from './fake-google.mjs';
import { seedMaps } from './map-checks.mjs';
import { seed as seedBookmarks } from '../shots/bookmarks.mjs';

const LIST = '/ui/database/bookmarks';
const opened = (id) => `${LIST}?open=${id}`;
const form = (id, action) => `form[action^="${LIST}/${id}/${action}"]`;
const NOTICE = '#notices .notice';

export function seedChecks(db, dir) {
  seedBookmarks(db, dir);
  seedMaps(db);
  db.exec(`INSERT INTO app_settings (key, value) VALUES ('maps.api_key', 'AIza-test');
    INSERT INTO dig_sessions (id, query, status, result_json, created_at) VALUES (7, '知らせから開く調べもの', 'done', '{"sources":[]}', '2025-01-01 00:00:00')`);
}

/** Google の地図の代わり。本物と同じ番地から、同じ呼び方で届ける */
const GOOGLE = {
  matches: (url) => url.startsWith('https://maps.googleapis.com/maps/api/js?'), type: 'text/javascript',
  body: `(() => { const google = (${fakeGoogle})(); window.google = { maps: google.maps }; window.drawnMap = google; window[new URL(document.currentScript.src).searchParams.get('callback')](); })()`,
};

const memoOf = (db, id) => db.prepare('SELECT memo FROM bookmarks WHERE id = ?').get(id)?.memo;
const exists = (db, id) => memoOf(db, id) !== undefined;

/** 画面からの書き換えは、どれもこの画面の Origin を付けて送り、通っていること */
function assertPosts(page, base, paths) {
  assert.deepEqual(page.posts.map(({ url, origin, status }) => `${new URL(url).pathname} ${origin} ${status}`), paths.map((path) => `${path} ${base} 303`));
}

/** 差し替えなら残り、画面ごと移れば消える印 */
const mark = (page) => page.evaluate(() => { window.isSamePage = true; });
const isSamePage = (page) => page.evaluate(() => window.isSamePage === true);

export const CHECKS = {
  'フォーム: 送ると Origin が付いて通り、一覧はそのままで、ひと言が出る': async ({ open, base, db }) => {
    const page = await open(opened(1));
    await mark(page);
    await page.fill('#detail textarea[name="memo"]', 'ブラウザから <b> & "引用"');
    await page.click(`${form(1, 'save')} button`);
    await page.has(NOTICE);
    assert.equal(await page.text(NOTICE), '保存しました');
    assertPosts(page, base, [`${LIST}/1/save`]);
    assert.equal(memoOf(db, 1), 'ブラウザから <b> & "引用"');
    assert(await isSamePage(page), '画面ごと移らない');
  },
  'JS が動かなくても、フォームは Origin が付いて通り、消す前に確かめの画面が出る': async ({ open, base, db }) => {
    const page = await open(LIST);
    await page.send('Emulation.setScriptExecutionDisabled', { value: true });
    await page.goto(opened(2));
    await page.leaves('保存', () => page.click(`${form(2, 'save')} button`));
    assert.equal(await page.text(NOTICE), '保存しました');
    await page.leaves('確かめの画面', () => page.click(`${form(2, 'delete')} button`));
    assert(exists(db, 2), 'まだ消えていない');
    await page.leaves('削除', () => page.click('#screen form.panel button.danger'));
    assert.equal(await page.text(NOTICE), '削除しました');
    assert(!exists(db, 2), '消えた');
    assert.deepEqual(page.posts.map(({ origin }) => origin), [base, base, base]);
  },
  '鍵: 断られたら尋ね、違えばもう一度尋ね、合えば同じ保存を送り直して、次からは尋ねない': async ({ open, db }) => {
    const page = await open(opened(1));
    // 公開用の名前で開いたときの断り方を、この場でまねる (この端末からは、鍵が無くても通る)
    await page.evaluate(() => {
      const send = window.fetch;
      window.sentKeys = [];
      window.fetch = (address, options = {}) => {
        if (!options.method) return send(address, options);
        const key = options.headers?.['x-memoria-bookmark-token'] ?? '';
        window.sentKeys.push(key);
        const refusal = '<main id="screen"><p data-needs-key id="failure">鍵が要ります</p></main>';
        return key === 'right-key' ? send(address, options) : Promise.resolve(new Response(refusal, { status: 403, headers: { 'content-type': 'text/html' } }));
      };
    });
    const answer = async (key) => {
      await page.has('dialog[open] input[type="password"]');
      await page.fill('dialog[open] input[type="password"]', key);
      await page.click('dialog[open] button[value="send"]');
    };
    const save = async (memo) => {
      await page.fill('#detail textarea[name="memo"]', memo);
      await page.click(`${form(1, 'save')} button`);
    };
    await save('鍵を付けて保存');
    await answer('wrong-key');
    await page.has('dialog[open] .failure:not([hidden])');
    await answer('right-key');
    await page.has(NOTICE);
    assert.equal(memoOf(db, 1), '鍵を付けて保存');
    await page.evaluate(() => document.getElementById('notices').replaceChildren());
    await save('覚えた鍵で保存');
    await page.has(NOTICE);
    assert.deepEqual(await page.evaluate(() => window.sentKeys), ['', 'wrong-key', 'right-key', 'right-key']);
  },
  'ファイル: 選んで送ると取り込まれる': async ({ open, base, db, work }) => {
    const file = join(work, 'import.json');
    writeFileSync(file, JSON.stringify({ bookmarks: [{ url: 'https://import.test/1', title: 'ブラウザから取り込み', memo: '', categories: [], html: '<p>あ</p>' }] }));
    const page = await open(LIST);
    await page.chooseFiles(`form[action="${LIST}/import"] input[type="file"]`, [file]);
    await page.click(`details:has(form[action="${LIST}/import"]) summary`);
    await page.click(`form[action="${LIST}/import"] button`);
    await page.has(NOTICE);
    assertPosts(page, base, [`${LIST}/import`]);
    assert.equal(db.prepare("SELECT COUNT(*) AS c FROM bookmarks WHERE title = 'ブラウザから取り込み'").get().c, 1);
  },
  '札を押すと右の枠だけが替わり、番地が進む。「戻る」で閉じる': async ({ open }) => {
    const page = await open(LIST);
    await mark(page);
    await page.click('#bookmark-3 .cover');
    await page.until('詳細が開く', () => !document.getElementById('detail').hidden && document.querySelector('#detail h2'));
    assert.equal(await page.evaluate(() => location.search), '?open=3');
    await page.evaluate(() => { history.back(); });
    await page.until('詳細が閉じる', () => document.getElementById('detail').hidden);
    assert.equal(await page.evaluate(() => location.pathname + location.search), LIST);
    assert(await isSamePage(page));
  },
  '検索は、打つとすぐ一覧だけが替わる': async ({ open }) => {
    const page = await open(LIST);
    await mark(page);
    await page.fill('input[name="q"]', 'チェックポイント');
    await page.hasNo('#bookmark-1');
    assert.match(await page.text('#bookmark-cards .card h3'), /チェックポイント/);
    assert.equal(await page.evaluate(() => document.activeElement.name), 'q', '打っている欄から離れない');
    assert(await isSamePage(page));
  },
  '削除は、窓で確かめる。「いいえ」なら何も送らない': async ({ open, base, db }) => {
    const page = await open(opened(5));
    page.answers = [false, true];
    const button = `${form(5, 'delete')} button`;
    await page.click(button);
    assert.deepEqual(page.questions, ['このブックマークを削除しますか？']);
    assert.deepEqual(page.posts, []);
    await page.click(button);
    await page.hasNo('#bookmark-5');
    assertPosts(page, base, [`${LIST}/5/delete`]);
    assert(!exists(db, 5), '消えた');
  },
  'Service Worker が入り、そのあとも前の番地・知らせの番地・共有の戻り先が開く': async ({ open }) => {
    const page = await open(LIST);
    await page.until('Service Worker がこの画面を受け持つ', () => navigator.serviceWorker.controller?.scriptURL.endsWith('/sw.js'));
    const place = () => page.evaluate(() => location.pathname + location.search);
    for (const [asked, shown] of [['/', LIST], ['/?tab=dig&dig=7', '/ui/dig?open=7'], ['/?tab=diary&date=2026-12-20', '/ui/diary?date=2026-12-20'], ['/?tab=weather', '/ui/database/weather'], ['/?tab=rss', '/ui/rss/discover']]) {
      await page.goto(asked);
      assert.equal(await place(), shown, asked);
      assert.deepEqual(page.problems, [], asked);
    }
    await page.goto('/share?text=no-address');
    assert.equal(await place(), LIST);
    assert.match(await page.text(NOTICE), /共有された URL を解釈できませんでした/);
  },
  'ホーム画面に置くための manifest とアイコンが読める': async ({ open }) => {
    const page = await open(LIST);
    const { url, errors, data } = await page.send('Page.getAppManifest');
    // critical でないものは注意 (share_target の enctype を書いていない、など)。Node 版と同じ manifest なので直さない
    assert.deepEqual([new URL(url).pathname, errors.filter(({ critical }) => critical)], ['/manifest.webmanifest', []]);
    const { start_url: start, scope, share_target: share, icons } = JSON.parse(data);
    assert.deepEqual([start, scope, share.action], ['/', '/', '/share']);
    const files = [...icons.map(({ src }) => `/${src}`), '/apple-touch-icon.png', '/favicon.svg', '/favicon.ico'];
    const broken = await page.evaluate(async (paths) => {
      const results = await Promise.all(paths.map((path) => new Promise((done) => {
        const image = new Image();
        image.onload = () => done(null);
        image.onerror = () => done(path);
        image.src = path;
      })));
      return results.filter(Boolean);
    }, files);
    assert.deepEqual(broken, []);
  },
  '初めての端末では案内に誘い、2 度目は誘わない': async ({ open }) => {
    const page = await open(LIST, { isFirstVisit: true });
    await page.evaluate(() => localStorage.removeItem('memoria.tutorial.shown'));		// 先に開いた画面が印を付けている (置き場は同じ)
    await page.goto(LIST);
    await page.until('誘いが出る', () => document.getElementById('popup').textContent.includes('はじめての Memoria'));
    await page.click('#popup [data-dismiss]');
    await page.until('誘いが閉じる', () => document.getElementById('popup').hidden);
    await page.goto(LIST);
    assert.equal(await page.evaluate(() => document.getElementById('popup').hidden), true);
  },
  '地図: Google の JS を読み込める CSP で、点と線を描く': async ({ open }) => {
    const page = await open('/ui/worklog/tracks?date=2026-03-05', { replies: [GOOGLE] });
    await page.until('点と線が描かれる', () => window.drawnMap?.markers().length > 0 && window.drawnMap.lines().length > 0);
    assert.deepEqual([...page.outside], []);
    await page.until('今の場所を待つ WebSocket がつながる', () => document.querySelector('#track-live')?.dataset.live === 'open');
  },
};

/** 失敗を見つける側が働いているか。わざと壊した画面で、4 つとも見つけること。見つけたあとは problems を空にする */
export async function checkTheTool({ open }) {
  const page = await open(LIST);
  await page.evaluate(() => {
    const code = document.createElement('script');
    code.textContent = 'window.isInlineRun = true';
    const image = new Image();
    image.src = '/nothing.png';
    const wide = document.createElement('p');
    wide.id = 'too-wide';
    wide.textContent = 'あ'.repeat(400);
    document.body.append(code, image, wide);
    const style = document.styleSheets[0];
    style.insertRule('#too-wide { white-space: nowrap; width: max-content; }', style.cssRules.length);
    setTimeout(() => { throw new Error('わざと'); });
  });
  await page.settle();
  const all = page.problems.join('\n');
  page.problems = [];
  assert.match(all, /security: .*(Content Security Policy|CSP)/i, all);
  assert.match(all, /JS の例外: .*わざと/, all);
  assert.match(all, /読み込めない: 404 \/nothing\.png/, all);
  assert.match(await page.overflow() ?? '', /too-wide/);
  assert.equal(await page.evaluate(() => window.isInlineRun === true), false);
}
