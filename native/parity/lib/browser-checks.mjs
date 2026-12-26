// 本物のブラウザでしか分からない動き: Origin の付き方・部分の差し替え・確かめの窓・Service Worker・manifest・地図の CSP。browser.mjs が流す。
// 種は shots/bookmarks.mjs と map-checks.mjs。1 つずつ新しいページで動き、書き換える行は互いに別
import assert from 'node:assert/strict';
import { once } from 'node:events';
import { writeFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { join } from 'node:path';
import { text } from 'node:stream/consumers';
import { setTimeout as sleep } from 'node:timers/promises';

import { fakeGoogle } from './fake-google.mjs';
import { seedMaps } from './map-checks.mjs';
import { seed as seedBookmarks } from '../shots/bookmarks.mjs';

/** 返事をするまで待たせておける、偽の LLM */
async function startHeldLlm() {
  const waiting = [];
  let asks = 0;
  const server = createServer(async (req, res) => {
    await text(req);
    asks += 1;
    waiting.push(res);
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return {
    base: `http://127.0.0.1:${server.address().port}`,
    async asked(count) {
      for (const deadline = Date.now() + 10_000; asks < count;) {
        assert(Date.now() < deadline, `LLM に ${count} 件目の頼みが届かない`);
        await sleep(20);
      }
    },
    answer(reply) {
      const content = JSON.stringify(reply);
      for (const res of waiting.splice(0)) res.writeHead(200, { 'content-type': 'application/json' }).end(JSON.stringify({ choices: [{ message: { role: 'assistant', content } }] }));
    },
    close() { server.closeAllConnections(); server.close(); },
  };
}

/** ページの中で動かす: これから開く WebSocket が、どれもつながらずに閉じる */
const withoutSocket = () => {
  window.WebSocket = class extends EventTarget {
    static OPEN = 1;
    readyState = 3;
    constructor() {
      super();
      setTimeout(() => this.dispatchEvent(new Event('close')));
    }
  };
};

function useLlm(db, { base }, tasks) {
  const add = db.prepare('INSERT OR REPLACE INTO app_settings (key, value) VALUES (?, ?)');
  add.run('llm.gamma.base_url', `${base}/v1`);
  for (const task of tasks) add.run(`llm.${task}.provider`, 'gamma');
}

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
  '裏の仕事は、終わったら知らせが届いて札が替わる。待つ間は取り直さず、知らせがつながらなければ数秒ごとに取り直す': async ({ open, db, work }) => {
    writeFileSync(join(work, 'data', 'html', 'held.html'), '<title>待つ記事</title><p>本文</p>');		// 種の sample.html は、上の「削除」で消えている
    db.exec("UPDATE bookmarks SET html_path = 'held.html' WHERE id IN (6, 7)");
    const llm = await startHeldLlm();
    useLlm(db, llm, ['summarize']);
    const seen = (page) => page.requests.filter(({ method, url }) => method === 'GET' && new URL(url).pathname === LIST).length;
    const summarize = async (page, id) => {
      await page.click(`${form(id, 'resummarize')} button`);
      await page.until('要約中になる', (card) => document.querySelector(card).textContent.includes('要約中'), `#bookmark-${id}`);
    };
    const hasSummary = (page, id, text) => page.until('できた要約が出る', ([card, wanted]) => document.querySelector(card).textContent.includes(wanted), [`#bookmark-${id} .summary`, text]);
    try {
      const page = await open(opened(6));
      await summarize(page, 6);
      await llm.asked(1);
      await sleep(1500);		// つないで、始めの答えで 1 度取り直すまで
      const count = seen(page);
      await sleep(5000);
      assert.equal(seen(page), count, '待つ間は取り直さない');
      llm.answer({ summary: '知らせで届いた要約', categories: ['x'] });
      await hasSummary(page, 6, '知らせで届いた要約');
      assert.equal(await page.evaluate(() => document.querySelector('#bookmark-6').dataset.refresh), '');

      const alone = await open(opened(7));
      await alone.evaluate(withoutSocket);
      await summarize(alone, 7);
      await llm.asked(2);
      const before = seen(alone);
      await sleep(5000);
      assert(seen(alone) > before, '数秒ごとに取り直す');
      llm.answer({ summary: '取り直して見つけた要約', categories: ['x'] });
      await hasSummary(alone, 7, '取り直して見つけた要約');
    } finally {
      llm.close();
    }
  },
  '時間のかかる操作は、1 秒で手を離して知らせを待ち、答えは 1 度で受け取る。知らせがつながらなくても受け取れる': async ({ open, db }) => {
    const llm = await startHeldLlm();
    useLlm(db, llm, ['cloud_validate']);
    const check = async (page, word) => {
      await page.fill('#dig-cloud form[action*="/cloud/word"] input[name="word"]', word);
      await page.click('#dig-cloud form[action*="/cloud/word"] button');
    };
    const asked = (page) => page.requests.filter(({ url }) => new URL(url).pathname.startsWith('/ui/answers/')).length;
    const isShown = (page, word) => page.until('答えの窓が開く', (wanted) => document.querySelector('#popup')?.textContent.includes(`「${wanted}」は、この雲との関係が薄いようです`), word);
    try {
      const page = await open('/ui/dig?cloud=1');
      await check(page, '遠い語');
      await llm.asked(1);
      await sleep(5000);
      assert.deepEqual(page.posts.map(({ status }) => status), [202]);
      assert.equal(asked(page), 0, '待つ間は取りに行かない');
      assert.equal(await page.evaluate(() => document.querySelector('#dig-cloud form[action*="/cloud/word"] button').textContent), 'チェック中…');
      llm.answer({ related: false, reason: '別の話題' });
      await isShown(page, '遠い語');
      assert.equal(asked(page), 1);

      const alone = await open('/ui/dig?cloud=1');
      await alone.evaluate(withoutSocket);
      await check(alone, '別の語');
      await llm.asked(2);
      await sleep(1500);
      llm.answer({ related: false, reason: '別の話題' });
      await isShown(alone, '別の語');
    } finally {
      llm.close();
    }
  },
  '終わりを待つ場所には、どれも動いている仕事の番号が付く。終われば消える': async ({ open, base, db }) => {
    const llm = await startHeldLlm();
    useLlm(db, llm, ['dig', 'dig_preview', 'cloud_extract', 'diary_work', 'diary_highlights', 'diary_weekly', 'meal_calorie', 'recommendation_agent', 'recommendation_synthesize']);
    db.exec(`INSERT INTO visit_events (url, domain, title, visited_at, source) VALUES ('https://a.test/', 'a.test', 'x', '2026-03-02T03:00:00.000Z', 'browser');
      INSERT INTO diary_entries (date, work_content, highlights, status) VALUES ('2026-03-03', '書いた', '書いた', 'done')`);
    const post = async (path, fields = {}) => {
      const response = await fetch(`${base}${path}`, { method: 'POST', redirect: 'manual', headers: { origin: base }, body: new URLSearchParams(fields) });
      assert.equal(response.status, 303, path);
      return response.headers.get('location');
    };
    try {
      const dig = await post('/ui/dig/start', { query: '待たせる調べもの' });
      const cloud = await post(`${LIST}/1/cloud`);
      await post('/ui/diary/2026-03-02/generate');
      await post('/ui/diary/weeks/2026-03-02/generate');
      db.exec("UPDATE app_settings SET value = '1' WHERE key = 'features.meals.auto_vision'");		// 種 (seedMaps) は切ってある
      await post('/ui/meals/new/manual', { description: 'カロリーを聞く食事' });
      const meals = db.prepare('SELECT MAX(id) AS estimated FROM meals').get();
      const eaten = db.prepare("INSERT INTO meals (photo_path, eaten_at, description, calories, ai_status) VALUES ('', '2026-03-02T03:00:00.000Z', '品を足す食事', 500, 'done')").run().lastInsertRowid;
      await post(`/ui/meals/${eaten}/additions/new`, { name: 'カロリーを聞く品' });
      await post('/ui/ai/recommend/run');
      const waiting = [[dig, ['#dig-result', '#dig-history li[data-chain]']], [cloud, ['#bookmark-cloud']], ['/ui/diary?date=2026-03-02', ['#diary-writing', '#diary-calendar', '#diary-weeks']], ['/ui/diary?week=2026-03-02', ['#diary-week']],
        ['/ui/meals', [`#meal-${meals.estimated}`, `#meal-${eaten}`]], ['/ui/ai/recommend', ['#recommendations']]];
      const page = await open(LIST);
      for (const [path, places] of waiting) {
        await page.goto(path);
        for (const place of places) assert.match(await page.evaluate((id) => document.querySelector(id)?.dataset.chain ?? 'その場所が無い', place), /^[0-9a-f-]{36}\/1$/, `${path} ${place}`);
      }
    } finally {
      llm.close();
    }
    const page = await open('/ui/diary?date=2026-03-02');
    await page.until('日記が終わる', () => document.querySelector('#diary-writing')?.dataset.chain === '');
    await page.goto('/ui/ai/recommend');
    await page.until('おすすめが終わる', () => document.querySelector('#recommendations')?.dataset.chain === '');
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
