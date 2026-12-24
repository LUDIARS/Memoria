// 画面の小さな JS (native/server/ui/assets/ui.js) の動きを、ブラウザの代わりに jsdom で確かめる: 部分の差し替え・ページ送り・確かめ・検索・取り直し。
//   MEMORIA_JSDOM=<jsdom を入れたディレクトリ> node native/parity/ui-script.mjs --native <memoria-server> [--server <server ディレクトリ>]
// jsdom はリポの依存に入れない。無ければ何もせずに終わる。見た目と、本物のブラウザでの動きは browser.mjs で確かめる
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { createRequire } from 'node:module';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';

import { openWith } from './lib/db-shape.mjs';
import { NO_CLAUDE, saveSettings, startFakeApi } from './lib/fake-llm-api.mjs';
import { MAP_CHECKS, seedMaps } from './lib/map-checks.mjs';
import { actioTask, startActio } from './lib/fake-actio.mjs';
import { settingChecks } from './lib/setting-checks.mjs';
import { startNativeServer } from './lib/servers.mjs';

const here = dirname(fileURLToPath(import.meta.url));
const { values: args } = parseArgs({ options: { native: { type: 'string' }, server: { type: 'string' } } });
assert(args.native, '--native <memoria-server> が要ります');
const serverDir = resolve(args.server ?? join(here, '..', '..', 'server'));

function loadJsdom() {
  try {
    return createRequire(join(resolve(process.env.MEMORIA_JSDOM ?? here), 'x.js'))('jsdom');
  } catch {
    console.log('skip ui-script: jsdom がありません (MEMORIA_JSDOM に、入れたディレクトリを書く)');
    process.exit(0);
  }
}
const { JSDOM } = loadJsdom();

const NO_SEARCH = 'http://198.51.100.7:1';		// 本物の検索エンジンへ聞きに行かせない
const LIST = '/ui/database/bookmarks';
const wait = (ms) => new Promise((done) => setTimeout(done, ms));
async function until(ready, what) {
  for (const deadline = Date.now() + 8000; Date.now() < deadline;) {
    if (ready()) return;
    await wait(20);
  }
  assert.fail(`起きなかったこと: ${what}`);
}

/** import と export の付いたファイルを、jsdom の中で動く 1 つの関数にする */
function runModule(window, name) {
  const source = readFileSync(join(here, '..', 'server', 'ui', 'assets', name), 'utf8');
  const exported = [...source.matchAll(/^export (?:async )?(?:function|const) (\w+)/gm)].map((found) => found[1]);
  window.modules ??= {};
  const code = source.replace(/^import \{([^}]+)\} from '\.\/([\w.-]+)';$/gm, "const {$1} = window.modules['$2'];").replace(/^export /gm, '');
  window.eval(`(() => {${code}\nwindow.modules['${name}'] = { ${exported.join(', ')} };})()`);
}

/** その画面のタブの JS を、読み込むものから順に動かす */
function runTabScripts(window) {
  const run = (name) => {
    if (window.modules[name]) return;
    const source = readFileSync(join(here, '..', 'server', 'ui', 'assets', name), 'utf8');
    for (const [, used] of source.matchAll(/^import .* from '\.\/([\w.-]+)';$/gm)) run(used);
    runModule(window, name);
  };
  for (const script of window.document.querySelectorAll('script[type="module"][src]')) {
    const name = script.getAttribute('src').split('/').at(-1);
    if (name !== 'pwa.js') run(name);
  }
}

/** ブラウザの FormData を、本物の fetch で送れるものにする */
async function sendable(window, body) {
  if (!(body instanceof window.FormData)) return body?.toString();
  const form = new FormData();
  for (const [name, value] of body) {
    if (typeof value === 'string') form.append(name, value);
    else form.append(name, new File([await value.arrayBuffer()], value.name, { type: value.type }));
  }
  return form;
}

/** 画面を 1 枚開いて、ui.js を動かす。fetch は本物のサーバへ送る (クッキーと Referer も、ブラウザと同じに付ける) */
async function openWindow(base, path, prepare) {
  const cookies = new Map();
  const requests = [];
  const go = async (address, options = {}) => {
    const url = new URL(address, base);
    requests.push(`${options.method ?? 'GET'} ${url.pathname}${url.search}`);
    const body = options.body;
    const response = await fetch(url, {
      method: options.method ?? 'GET', body, redirect: 'manual', signal: undefined,
      headers: {
        ...options.headers, 'sec-fetch-site': 'same-origin', referer: options.referer, cookie: [...cookies.values()].join('; '),
        ...body !== undefined && { ...typeof body === 'string' && { 'content-type': 'application/x-www-form-urlencoded' }, origin: base },
      },
    });
    for (const cookie of response.headers.getSetCookie()) cookies.set(cookie.split('=')[0], cookie.split(';')[0]);
    if (response.status !== 303) return { response, url: url.href };
    return { ...await go(response.headers.get('location'), { referer: options.referer }), redirected: true };
  };
  const first = await go(path, { referer: '' });
  const dom = new JSDOM(await first.response.text(), { url: first.url, runScripts: 'outside-only', pretendToBeVisual: true });
  const { window } = dom;
  window.fetch = async (address, options = {}) => {
    const { response, url, redirected = false } = await go(new URL(address, window.location.href).href, { ...options, body: await sendable(window, options.body), referer: window.location.href });
    return { ok: response.ok, status: response.status, url, redirected, text: () => response.text(), json: () => response.json() };
  };
  window.matchMedia = () => ({ matches: false, addEventListener() {} });
  window.asked = [];
  window.confirm = (question) => { window.asked.push(question); return window.answer ?? true; };
  window.CSS ??= {};
  window.CSS.escape ??= (value) => value;
  // jsdom には無いもの
  window.navigator.geolocation = { getCurrentPosition: (found, failed) => (window.position ? found({ coords: window.position }) : failed({ code: 1 })) };
  window.opened = [];
  window.open = (address) => window.opened.push(address);
  window.localStorage.setItem('memoria.tutorial.shown', '1');		// 初めての端末に出る案内は、確かめるときだけ prepare で外す
  prepare?.(window, JSDOM);
  runModule(window, 'ui.js');
  runTabScripts(window);
  const { document } = window;
  return {
    window, document, requests, $: (selector) => document.querySelector(selector), all: (selector) => [...document.querySelectorAll(selector)],
    click: (selector) => document.querySelector(selector).dispatchEvent(new window.MouseEvent('click', { bubbles: true, cancelable: true })),
    close: () => window.close(),
  };
}

const CHECKS = {
  '札を押すと、右の枠だけが差し替わり、番地が進む': async (open) => {
    const page = await open(LIST);
    const cards = page.$('#bookmark-cards');
    page.click('#bookmark-60 .cover');
    await until(() => !page.$('#detail').hidden, '詳細が開く');
    assert.equal(page.$('#detail h2').textContent, '題名 60');
    assert.equal(page.$('#bookmark-cards'), cards, '一覧はそのまま');
    assert.match(page.window.location.search, /open=60/);
    page.click('#detail [data-close]');
    await until(() => page.$('#detail').hidden, '詳細が閉じる');
    assert.equal(page.window.location.search, '');
  },
  '続きを足すと、一覧の後ろに並ぶ。選んだ印は残る': async (open) => {
    const page = await open(LIST);
    page.$('#bookmark-60 .pick').checked = true;
    page.$('#bookmark-60 .pick').dispatchEvent(new page.window.Event('change', { bubbles: true }));
    assert.equal(page.$('#picked').hidden, false);
    assert.equal(page.$('#picked b').textContent, '1');
    page.click('[data-append]');
    await until(() => page.all('.card').length === 60, '60 枚になる');
    assert.equal(page.$('[data-append]'), null);
    assert.equal(page.$('#bookmark-60 .pick').checked, true);
    assert.equal(page.window.location.search, '');
  },
  '保存すると、札と枠だけが新しくなり、ひと言が出る': async (open) => {
    const page = await open(`${LIST}?open=59`);
    page.$('#detail [name="memo"]').value = '1 行目\n2 行目';
    page.$('#detail [name="categories"]').value = 'a, b';
    page.$('#detail form.foundation-form').requestSubmit();
    await until(() => page.$('.notice'), 'ひと言が出る');
    assert.equal(page.$('.notice').textContent, '保存しました');
    assert.equal(page.$('#detail [name="memo"]').value, '1 行目\n2 行目');
    assert.deepEqual(page.all('#bookmark-59 .badge').map((label) => label.textContent), ['a', 'b']);
    assert.match(page.window.location.search, /open=59/);
  },
  '後ろのページの札は、保存しても消えない': async (open) => {
    const page = await open(`${LIST}`);
    page.click('[data-append]');
    await until(() => page.$('#bookmark-3'), '後ろのページが足される');
    page.click('#bookmark-3 .cover');
    await until(() => page.$('#detail h2')?.textContent === '題名 3', '詳細が開く');
    page.$('#detail form.foundation-form').requestSubmit();
    await until(() => page.$('.notice'), 'ひと言が出る');
    assert.ok(page.$('#bookmark-3'));
  },
  '消す前に聞く。「いいえ」なら何も送らない': async (open) => {
    const page = await open(`${LIST}?open=58`);
    const form = page.$('#detail form[action$="/58/delete"]');
    page.window.answer = false;
    form.requestSubmit();
    await wait(100);
    assert.deepEqual([page.window.asked, page.requests.filter((one) => one.startsWith('POST'))], [['このブックマークを削除しますか？'], []]);
    page.window.answer = true;
    form.requestSubmit();
    await until(() => !page.$('#bookmark-58'), '札が消える');
    assert.equal(page.$('#detail').hidden, true);
    assert.equal(page.$('.notice').textContent, '削除しました');
    assert.equal(page.window.location.search, '', '消したものの番号が、番地に残らない');
  },
  '押したボタンで送っても、フォームの送り先へ届く。送っている間は文字が変わる': async (open) => {
    const page = await open(`${LIST}?open=57`);
    const button = page.$('#detail form.foundation-form button');
    // ブラウザの button.formAction は、書いていなければ今の番地を返す
    Object.defineProperty(button, 'formAction', { get: () => page.window.location.href });
    button.click();
    assert.equal(button.textContent, '保存中…');
    await until(() => page.$('.notice'), 'ひと言が出る');
    assert.ok(page.requests.includes(`POST ${LIST}/57/save`));
  },
  '断られたら、打った文字を残して、わけを出す': async (open) => {
    const page = await open(LIST);
    page.$('[name="url"]').value = 'ftp://x';
    page.$('form[action$="/add"]').requestSubmit();
    await until(() => page.$('.notice.warning'), '警告が出る');
    assert.match(page.$('.notice').textContent, /http\/https/);
    assert.equal(page.$('[name="url"]').value, 'ftp://x');
    assert.equal(page.$('form[action$="/add"] button').textContent, '+ 追加');
  },
  '打つと探し、番地も変わる': async (open) => {
    const page = await open(LIST);
    page.$('[name="q"]').value = '題名 12';
    page.$('[name="q"]').dispatchEvent(new page.window.Event('input', { bubbles: true }));
    await until(() => page.all('.card').length === 1, '1 件になる');
    assert.equal(new URLSearchParams(page.window.location.search).get('q'), '題名 12');
    assert.equal(page.$('[name="q"]').value, '題名 12');
  },
  '要約を待つ札だけを取り直し、できたら止まる': async (open, db) => {
    db.prepare("UPDATE bookmarks SET status = 'pending' WHERE id = 50").run();
    const page = await open(LIST);
    page.$('[name="q"]').value = '書きかけ';
    db.prepare("UPDATE bookmarks SET status = 'done', summary = 'できた要約' WHERE id = 50").run();
    await until(() => page.$('#bookmark-50 .summary').textContent === 'できた要約', '札が新しくなる');
    assert.equal(page.$('#bookmark-50').dataset.refresh, '');
    assert.equal(page.$('[name="q"]').value, '書きかけ');
    const count = page.requests.length;
    await wait(4500);
    assert.equal(page.requests.length, count, '止まる');
  },
  '語の窓は浮かんで閉じ、番地は変わらない': async (open) => {
    const page = await open(`${LIST}?open=1`);
    page.click('.word');
    await until(() => !page.$('#popup').hidden, '窓が開く');
    assert.match(page.window.location.search, /^\?open=1$/);
    page.$('#popup form[action$="/dictionary"]').requestSubmit();
    await until(() => page.$('#popup').hidden, '押すと閉じる');
    assert.match(page.$('.notice').textContent, /辞書に登録しました/);
    page.click('.word');
    await until(() => !page.$('#popup').hidden, 'もう一度開く');
    page.document.dispatchEvent(new page.window.KeyboardEvent('keydown', { key: 'Escape' }));
    assert.equal(page.$('#popup').hidden, true);
  },
  '図の中の語を押すと語の窓が開き、前のディグにつながる語なら、書きかけを残してそれを開く': async (open) => {
    const page = await open('/ui/dig?open=1');
    page.$('#dig-query').value = '書きかけ';
    page.click('.graph-node:not(.past)');
    await until(() => !page.$('#popup').hidden, '窓が開く');
    page.document.dispatchEvent(new page.window.KeyboardEvent('keydown', { key: 'Escape' }));
    page.click('.graph-node.past');
    await until(() => page.$('#dig-result h2').textContent.includes('同期 の話'), '前のディグが開く');
    assert.equal(new URLSearchParams(page.window.location.search).get('open'), '2');
    assert.equal(page.$('#dig-query').value, '書きかけ');
  },
  'ディグは Ctrl + Enter で送る。調査が済んだら、取り直しが止まる': async (open, db) => {
    const page = await open('/ui/dig?word=語');
    const field = page.$('#dig-query');
    assert.equal(field.selectionStart, field.value.length);
    field.dispatchEvent(new page.window.KeyboardEvent('keydown', { key: 'Enter', ctrlKey: true, bubbles: true, cancelable: true }));
    await until(() => page.requests.includes('POST /ui/dig/start'), '送る');
    await until(() => page.$('#dig-result .failure'), '終わりまで出る');
    assert.equal(page.$('#dig-result').dataset.refresh, '');
    assert.equal(db.prepare('SELECT query FROM dig_sessions WHERE id = 3').get().query, '語 について');
  },
  'あとから読み込む所が失敗したら、わけと「もう一度」を出す': async (open) => {
    const page = await open('/ui/notes');
    await until(() => page.$('#notes .failure'), 'わけが出る');
    assert.ok(page.$('#notes button'));
  },
  'ニュース: 記事を開くと既読になる。続きのページの札も、番地を変えずにその札だけが替わる': async (open, db) => {
    db.exec("INSERT INTO rss_feeds (id, url, enabled) VALUES (1, 'https://a.test/', 0)");
    const add = db.prepare("INSERT INTO rss_articles (id, feed_id, guid, url, title, ai_status, published_at) VALUES (?, 1, ?, 'https://a.test/x', ?, 'skip', ?)");
    for (let id = 1; id <= 65; id += 1) add.run(id, `g${id}`, `記事 ${id}`, new Date(Date.UTC(2026, 0, 1) - id * 60_000).toISOString());
    const page = await open('/ui/rss/latest');
    page.click('#article-2 h3 a');
    await until(() => page.$('#article-2.read'), '既読になる');
    assert.ok(db.prepare('SELECT read_at FROM rss_articles WHERE id = 2').get().read_at);
    assert.equal(page.$('#article-2 .mark-read'), null);
    page.click('#news-more a');
    await until(() => page.$('#article-65'), '続きが足される');
    const before = page.window.location.href;
    page.$('#article-65 form[action$="/star"]').requestSubmit();
    await until(() => page.$('#article-65').textContent.includes('⭐ 外す'), '星が付く');
    assert.equal(page.window.location.href, before);
    assert.ok(page.$('#article-1'));
  },
  'AI 記事: タグを探すと候補だけが替わり、押すと絞り込まれる': async (open, db) => {
    const add = db.prepare("INSERT INTO ai_articles (title, body_md, origin, tags, created_at) VALUES (?, 'x', 'digest', ?, '2026-01-01T00:00:00Z')");
    add.run('C++ の記事', JSON.stringify([{ category: '言語', value: 'C++' }]));
    add.run('ほかの記事', '[]');
    const page = await open('/ui/ai/articles');
    const list = page.$('#articles');
    page.$('[name="find"]').value = 'c+';
    page.$('[name="find"]').dispatchEvent(new page.window.Event('input', { bubbles: true }));
    await until(() => page.$('#found-tags a'), '候補が出る');
    assert.equal(page.$('#articles'), list);
    page.click('#found-tags a');
    await until(() => page.$('#articles').children.length === 1, '絞り込まれる');
    assert.ok(page.$('#articles').textContent.includes('C++ の記事'));
  },
  '日記: 日を選ぶと、暦と日記だけが替わる。メモを保存しても、書きかけの指示は残る': async (open, db) => {
    db.exec("INSERT INTO diary_entries (date, work_content, status) VALUES ('2026-03-07', '本文 7', 'done')");
    const page = await open('/ui/diary?month=2026-03');
    const calendar = page.$('#diary-calendar');
    page.click('.day[title^="2026-03-07"]');
    await until(() => page.$('#diary-writing'), '日記が開く');
    assert.notEqual(page.$('#diary-calendar'), calendar);
    assert.equal(page.$('.day.selected').title, '2026-03-07: あり');
    page.$('[name="improve"]').value = '書きかけ';
    page.$('[name="notes"]').value = '新しいメモ';
    page.$('form[action$="/notes"]').requestSubmit();
    await until(() => page.$('.notice'), 'ひと言が出る');
    assert.equal(page.$('[name="improve"]').value, '書きかけ');
    assert.equal(db.prepare("SELECT notes FROM diary_entries WHERE date = '2026-03-07'").get().notes, '新しいメモ');
  },
  '日記: AI ノートを、古い日から 1 日ずつ続けて作る。止めれば、いまの日で終わる': async (open, db) => {
    for (const day of ['01', '02', '03']) db.prepare("INSERT INTO diary_entries (date, status) VALUES (?, 'done')").run(`2026-03-${day}`);
    const llm = await startFakeApi();		// 空の返事 = 記事にする話題なし
    saveSettings(db, { 'llm.article_topics.provider': 'gamma', 'llm.gamma.base_url': `${llm.base}/scripted/v1` });
    const page = await open('/ui/diary/ai-notes?from=2026-03-01&to=2026-03-31');
    assert.equal(page.$('#make-notes').hidden, false);
    page.click('#make-notes .start');
    page.click('#make-notes .stop');
    await until(() => page.$('.progress-text').textContent.startsWith('停止しました'), '止まる');
    const sent = () => page.requests.filter((request) => request.startsWith('POST'));
    assert.deepEqual(sent(), ['POST /ui/diary/2026-03-01/ai-note']);
    page.click('#make-notes .start');
    await until(() => page.$('.progress-text').textContent === '終わりました: 成功 2 日 / 失敗 0 日', '残りの日が終わる');
    assert.deepEqual(sent().slice(1), ['POST /ui/diary/2026-03-02/ai-note', 'POST /ui/diary/2026-03-03/ai-note']);
    assert.match(page.$('#note-2026-03-02 .result').textContent, /^✅ 2026-03-02: AI記事/);
    llm.close();
  },
  ...MAP_CHECKS({ until, wait }),

  //G5
  'タスク: 札をつまんで落とすと済みになる。あとから読み込んだ札でも同じ': async (open) => {
    const page = await open('/ui/tasks');
    await until(() => page.$('#task-1'), 'タスクが出る');
    const drag = (type, target) => {
      const event = new page.window.Event(type, { bubbles: true, cancelable: true });
      event.dataTransfer = { setData() {} };
      target.dispatchEvent(event);
      return event;
    };
    assert.equal(drag('dragover', page.$('#task-drop')).defaultPrevented, false, '何もつまんでいない');
    drag('dragstart', page.$('#task-1 .cover'));
    await until(() => page.document.body.classList.contains('dragging-task'), '落とす所が出る');
    assert.equal(drag('dragover', page.$('#task-drop')).defaultPrevented, true);
    drag('drop', page.$('#task-drop'));
    await until(() => !page.$('#task-1'), '札が消える');
    assert.equal(page.$('.notice').textContent, '済みにしました');
    assert.ok(page.$('#task-2'));
    assert.equal(page.document.body.classList.contains('dragging-task'), false);
  },
  'タスク: 期日のボタンが欄に入れる': async (open) => {
    const page = await open('/ui/tasks/board?open=new');
    page.click('[data-due]');
    assert.match(page.$('[name="due_at"]').value, /^\d{4}-\d\d-\d\dT23:59$/);
  },
  '作業場所: 現在地を調べてからチェックインし、断られたら何も送らない': async (open, db) => {
    db.exec("INSERT INTO work_locations (name, latitude, longitude) VALUES ('喫茶店', 35.5, 139.5)");
    const page = await open('/ui/database/workplace');
    page.$('form[data-position]').requestSubmit();
    await until(() => page.$('.notice.warning'), '警告が出る');
    assert.match(page.$('.notice').textContent, /位置情報が許可/);
    assert.deepEqual(page.requests.filter((one) => one.startsWith('POST')), []);
    page.window.position = { latitude: 35.5, longitude: 139.5 };
    page.$('form[data-position]').requestSubmit();
    await until(() => page.$('.notice')?.textContent === '📍 喫茶店 (0m)', '場所が分かる');
    assert.equal(page.$('form[data-position] [name="latitude"]').value, '');
  },
  '作業場所: 現在地のボタンは 1 つで、書いてある名前は変えない': async (open) => {
    const page = await open('/ui/database/workplace?open=new');
    page.window.position = { latitude: 35.12345678, longitude: 139 };
    page.$('#detail [name="name"]').value = '書いた名前';
    const buttons = [...page.document.querySelectorAll('#detail button')].filter((button) => button.textContent.includes('現在地'));
    assert.equal(buttons.length, 1);
    buttons[0].click();
    await until(() => page.$('[data-status="position"]').textContent === '位置だけを入れました', '調べ終わる');
    assert.deepEqual(['latitude', 'longitude', 'name'].map((name) => page.$(`#detail [name="${name}"]`).value), ['35.123457', '139.000000', '書いた名前']);
  },
  '作業場所: 「現在地から登録」は、開いたらすぐに位置を入れる': async (open) => {
    const page = await open('/ui/database/workplace');
    page.window.position = { latitude: 35.5, longitude: 139.5 };
    page.click('a[href$="open=here"]');
    await until(() => page.$('#detail [name="latitude"]')?.value === '35.500000', '緯度が入る');
  },
  'エラー: つながらなかった要求を覚えておき、エラーの画面に出す': async (open) => {
    const page = await open('/ui/worklog/errors');
    assert.equal(page.$('#page-errors').hidden, true);
    page.window.dispatchEvent(new page.window.Event('error'));
    assert.equal(page.$('#page-errors-link').textContent, '⚠ エラーを確認 (1)');
    const kept = page.window.sessionStorage.getItem('memoria.pageErrors.v1');
    const again = await open('/ui/worklog/errors', (window) => window.sessionStorage.setItem('memoria.pageErrors.v1', kept));
    assert.equal(again.$('#page-errors').hidden, false);
    assert.match(again.$('#page-errors li').textContent, /画面の実行エラー \/ui\/worklog\/errors$/);
    assert.equal(again.$('#page-errors-link'), null);
  },
  'エラー: サーバにつながらないときは、鍵のような長い文字を伏せて覚える': async (open) => {
    const page = await open('/ui/worklog/errors', (window) => {
      const send = window.fetch;
      window.fetch = (address, options) => (String(address).includes('/lost/') ? Promise.reject(new TypeError('x')) : send(address, options));
    });
    await assert.rejects(page.window.fetch(`/lost/${'k'.repeat(50)}?q=1`));
    const [error] = JSON.parse(page.window.sessionStorage.getItem('memoria.pageErrors.v1'));
    assert.deepEqual([error.kind, error.path], ['サーバにつながりません', '/lost/:id']);
  },
  '本: 評価を変えると、押さなくても送られ、お気に入りから外れる': async (open, db) => {
    db.exec("INSERT INTO books (id, title, title_key, rating, created_at, updated_at) VALUES (1, '本', 'x', 5, 'x', 'x')");
    const page = await open('/ui/books');
    page.$('#book-1 select').value = '2';
    page.$('#book-1 select').dispatchEvent(new page.window.Event('change', { bubbles: true }));
    await until(() => !page.$('#book-1'), '札が消える');
    assert.equal(db.prepare('SELECT rating FROM books').get().rating, 2);
  },
  'LLM: 契約の残りは、開いたあとに取りに行き、長さを変えても集計はそのまま': async (open) => {
    const page = await open('/ui/llm');
    await until(() => page.$('#llm-remaining .failure'), 'わけが出る');
    const numbers = page.$('#llm-numbers');
    page.$('#llm-remaining select').value = '1d';
    page.$('#llm-remaining select').dispatchEvent(new page.window.Event('change', { bubbles: true }));
    await until(() => page.window.location.search === '?span=1d' && page.$('#llm-remaining select')?.value === '1d' && page.$('#llm-remaining .failure'), '選んだ長さで出し直す');
    assert.equal(page.$('#llm-numbers'), numbers);
  },
  '交通: 打つと駅の候補が出て、押すと Google Maps が開く': async (open, db) => {
    db.exec("INSERT INTO stations (name, line, prefecture, lat, lon, is_terminal, imported_at) VALUES ('東京', '山手線', '東京都', 35.68, 139.76, 1, 'x'), ('東京', '中央線', '東京都', 35.68, 139.76, 1, 'x')");
    const page = await open('/ui/transit/search');
    const from = page.$('[name="from"]');
    Object.defineProperty(from, 'list', { get: () => page.$('#stations-from') });		// jsdom には無い
    from.value = '東';
    from.dispatchEvent(new page.window.Event('input', { bubbles: true }));
    await until(() => page.$('#stations-from option'), '候補が出る');
    assert.equal(page.$('#stations-from option').value, '東京');
    assert.match(page.$('#stations-from option').label, /^東京 · 東京都 · 山手線 ほか 1 路線 · [\d.]+km$/);
    from.value = '東京 & 駅';
    page.$('[name="to"]').value = '品川';
    page.$('form[data-route]').requestSubmit();
    await until(() => page.$('#route h2'), '区間が出る');
    const maps = new URL(page.window.opened[0]);
    assert.deepEqual([maps.host, maps.searchParams.get('origin'), maps.searchParams.get('destination')], ['www.google.com', '東京 & 駅', '品川']);
    assert.equal(from.value, '東京 & 駅');
  },

  //G8
  ...settingChecks(until),
};

function seed(db) {
  saveSettings(db, NO_CLAUDE);
  const dig = db.prepare("INSERT INTO dig_sessions (id, query, status, result_json, created_at) VALUES (?, ?, 'done', ?, '2025-01-01 00:00:00')");
  dig.run(1, '描画', JSON.stringify({ sources: [{ url: 'https://a.test/', title: '同期 同期 GPU GPU', snippet: '', topics: [] }] }));
  dig.run(2, '同期 の話', '{"sources":[]}');
  const add = db.prepare("INSERT INTO bookmarks (id, url, title, html_path, status, created_at, updated_at) VALUES (?, ?, ?, '', 'done', ?, '2025-01-01 00:00:00')");
  for (let id = 1; id <= 60; id += 1) add.run(id, `https://a.test/${id}`, `題名 ${id}`, `2025-01-01 00:${String(id - 1).padStart(2, '0')}:00`);
  db.prepare("INSERT INTO word_clouds (origin, origin_bookmark_id, label, status, result_json) VALUES ('bookmark', 1, 'x', 'done', ?)").run(JSON.stringify({ words: [{ word: '語', weight: 5, kept: true }] }));
  seedMaps(db);
}

let failures = 0;
for (const [title, check] of Object.entries(CHECKS)) {
  const dataDir = mkdtempSync(join(tmpdir(), 'memoria-ui-script-'));
  execFileSync(resolve(args.native), ['migrate', '--data', dataDir], { stdio: 'ignore' });
  const db = openWith(serverDir)(join(dataDir, 'memoria.db'));
  seed(db);
  const actio = await startActio({ tasks: [actioTask('a', { title: 'タスク 1' }), actioTask('b', { title: 'タスク 2' })] });
  const server = await startNativeServer(resolve(args.native), { serverDir, dataDir, env: { MEMORIA_DUCKDUCKGO_BASE: NO_SEARCH, MEMORIA_BING_BASE: NO_SEARCH, ACTIO_URL: actio.base } });
  const pages = [];
  try {
    await check(async (path, prepare) => { pages.push(await openWindow(`http://localhost:${server.port}`, path, prepare)); return pages.at(-1); }, db);
    console.log(`ok   ${title}`);
  } catch (error) {
    failures += 1;
    console.log(`FAIL ${title}\n${error.stack}`);
  } finally {
    for (const page of pages) page.close();
    db.close();
    await server.stop();
    await actio.stop();
    rmSync(dataDir, { recursive: true, force: true });
  }
}
process.exit(failures === 0 ? 0 : 1);
