// 画面: データベース > ブックマーク・語の窓・ノート・設定 > 通知。同じ操作を Node 版は API へ、C++ 版はフォームで送り、終わりの DB が同じことを確かめる
import { mkdirSync, writeFileSync } from 'node:fs';
import { once } from 'node:events';
import { createServer } from 'node:http';
import { join } from 'node:path';
import { text } from 'node:stream/consumers';

import { replyMark, startFakeApi } from '../lib/fake-llm-api.mjs';
import { startOutside } from '../lib/outside.mjs';
import { allJobsDone } from '../lib/waiting.mjs';

export { fixRow } from '../lib/screens.mjs';

export const files = ['html'];

const LIST = '/ui/database/bookmarks';
const word = (name, weight, more = {}) => ({ word: name, weight, sources: 1, kept: true, reason: '', ...more });
const CLOUD = { summary: '要約', words: [word('GPU', 100), word('隠した語', 40), word('除いた語', 30, { kept: false }), word('<b>', 5)] };
const SUMMARY = { summary: '新しい要約', categories: ['web', '新しい分類'] };

function seedWith(llm) {
  return (db, dir) => {
    mkdirSync(join(dir, 'html'), { recursive: true });
    writeFileSync(join(dir, 'html', 'a.html'), `<title>A</title><p>本文 ${replyMark(SUMMARY)}</p>`);
    writeFileSync(join(dir, 'html', 'b.html'), `<title>B</title><p>本文 ${replyMark(CLOUD)}</p>`);
    db.exec(`INSERT INTO app_settings (key, value) VALUES ('llm.cloud_extract.provider', 'gamma'), ('llm.summarize.provider', 'gamma'), ('llm.gamma.base_url', '${llm.base}/scripted/v1')`);
    const add = db.prepare("INSERT INTO bookmarks (id, url, title, html_path, summary, memo, status, error, created_at, updated_at, last_accessed_at, access_count) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, '2025-01-01 00:00:00', ?, ?)");
    add.run(1, 'https://a.test/1?x=1&y=2', '題名 <script>alert(1)</script>', 'a.html', '要約 & "引用"', 'メモ 1\n2 行目', 'done', null, '2025-01-01 00:00:00', '2025-03-01 00:00:00', 3);
    add.run(2, 'javascript:alert(1)', 'リンクにしない URL', '', null, '', 'error', '読めません', '2025-01-02 00:00:00', null, 0);
    add.run(3, 'https://b.test/3', '語の元', 'b.html', '要約', '</textarea><b>', 'done', null, '2025-01-03 00:00:00', null, 0);
    for (let index = 0; index < 60; index += 1) add.run(100 + index, `https://many.test/${index}`, `題名 ${index}`, index === 1 ? 'gone.html' : '', null, '', 'done', null, `2024-01-01 00:${String(index).padStart(2, '0')}:00`, null, 0);
    db.exec("INSERT INTO bookmark_categories (bookmark_id, category) VALUES (1, 'web'), (1, 'あ & い'), (3, 'web')");
    db.exec("INSERT INTO accesses (bookmark_id, accessed_at) VALUES (1, '2025-01-01 00:00:00'), (1, '2025-03-01 00:00:00')");
    db.exec("INSERT INTO push_subscriptions (id, endpoint, p256dh, auth, user_agent) VALUES (1, 'https://push.test/1', 'k', 'a', '<端末>')");
  };
}

/** 手元の Tabula。登録は受け、編集画面の確かめにも答える */
async function startTabula() {
  const server = createServer(async (req, res) => {
    const body = await text(req);
    const answer = req.url.includes('/imports') ? { url: 'x', note: { id: 'n-1', title: JSON.parse(body).bundle.note.title } }
      : /pages\/p-1/.test(req.url) ? { document: { html: '<p>記事の本文</p><script>x</script>' } }
      : req.url.includes('/pages') ? { items: [{ id: 'p-1', title: '共有の <i>記事</i>', ownerName: '持ち主', updatedAt: '2026-01-02T03:04:05Z' }], nextOffset: 20 }
      : { mode: 'local' };
    res.writeHead(200, { 'content-type': 'application/json' }).end(JSON.stringify(answer));
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return { base: `http://127.0.0.1:${server.address().port}`, stop: () => { server.closeAllConnections(); server.close(); } };
}

const open = (path, more = {}) => ({ screen: { path, ...more } });
/** API の要求と、同じことをするフォーム */
const both = (method, path, body, screen, note) => ({ method, path, body, screen, note });

const LOOKING = [
  open('/ui/', { shows: ['📚 ブックマーク'] }), open('/ui', { shows: ['📚 ブックマーク'] }), open('/ui/?share=ok&u=https%3A%2F%2Fa.test%2F%3Cb%3E', { shows: ['📌 「https://a.test/&lt;b&gt;」を受け付けました'] }), open('/ui/database', { shows: ['bookmark-cards'] }),
  open(LIST, { shows: ['題名 &lt;script&gt;', '要約 &amp; &quot;引用&quot;', '50 / 63 件表示中', 'もっと表示 (残り 13 件)', 'offset=50', 'あ &amp; い', '要約失敗', '2025/1/1 9:00:00'], hides: ['<script>alert', '="javascript:'] }),
  open(`${LIST}?offset=50`, { shows: ['63 / 63 件表示中'], hides: ['もっと表示'] }), open(`${LIST}?category=web&sort=title_asc`, { shows: ['2 / 2 件表示中', 'value="title_asc" selected'] }), open(`${LIST}?q=%E7%84%A1%E3%81%84%E8%AA%9E`, { shows: ['当てはまるブックマークはありません'] }), both('GET', '/api/bookmarks/x', undefined, { path: `${LIST}?offset=x&sort=x&open=x`, shows: ['50 / 63'] }),
  open(`${LIST}?open=1`, { shows: ['id="detail" class="detail" >', 'href="https://a.test/1?x=1&amp;y=2"', 'web, あ &amp; い', 'メモ 1\n2 行目</textarea>', '保存したページを開く', 'Tabulaに登録', '2025/3/1 9:00:00'] }),
  open(`${LIST}?open=2`, { shows: ['<span>javascript:alert(1)</span>', '要約失敗 (読めません)'], hides: ['保存したページを開く', 'href="javascript:'] }), open(`${LIST}?open=3`, { shows: ['&lt;/textarea&gt;&lt;b&gt;'] }), both('GET', '/api/bookmarks/999', undefined, { path: `${LIST}?open=999`, shows: ['class="detail" hidden'] }),
  open('/ui/words?word=%3Cb%3E&source=x', { shows: ['&lt;b&gt;', '辞書に登録', '/ui/dig?word=%3Cb%3E&amp;source=x'] }), open('/ui/settings/notices', { shows: ['data-key="', '&lt;端末&gt;', '有効'] }),
  open('/ui/none', { status: 404, shows: ['この番地の画面はありません'] }), open('/ui/database/none', { status: 404 }), open('/ui/assets/ui.js', { shows: ['export function enhance'] }), open('/ui/assets/none.js', { status: 404 }), open('/ui/parts/activity', { shows: ['id="activity"'], hides: ['<html'] }),
];

const edit = (id, body, form, note) => both('PATCH', `/api/bookmarks/${id}`, body, { path: `${LIST}/${id}/save`, form, from: `${LIST}?open=${id}`, shows: ['保存しました'] }, note);
const CHANGING = [
  edit(1, { memo: '直したメモ\n2 行目\n', categories: ['web', '読む', 'ぶん&るい'] }, { memo: '直したメモ\n2 行目\n', categories: ' web, 読む ,,ぶん&るい ' }, '改行と、カンマで区切った分類'),
  edit(3, { memo: '', categories: [] }, { memo: '', categories: ' , ' }, '全部を消す'),
  { method: 'PATCH', path: '/api/bookmarks/999', body: { memo: '', categories: [] }, screen: { path: `${LIST}/999/save`, form: { memo: '', categories: '' }, status: 404, shows: ['id="failure"', 'not found'] }, note: '無い番号' },
  { screen: { path: `${LIST}/100/delete`, form: { confirm: 'このブックマークを削除しますか？' }, shows: ['このブックマークを削除しますか？', 'はい'] }, note: '確かめるまで消さない' },
  both('DELETE', '/api/bookmarks/100', undefined, { path: `${LIST}/100/delete`, form: { x: '1' }, from: `${LIST}?category=web`, shows: ['削除しました', '1 / 1 件'] }),
  both('POST', '/api/import', { bookmarks: [{ url: 'https://import.test/1', title: '取り込み', memo: 'm', categories: ['c'], html: '<p>あ</p>' }, { url: 'https://b.test/3' }] },
    { path: `${LIST}/import`, files: { file: { filename: 'export.json', type: 'application/json', content: JSON.stringify({ version: 1, bookmarks: [{ url: 'https://import.test/1', title: '取り込み', memo: 'm', categories: ['c'], html: '<p>あ</p>' }, { url: 'https://b.test/3' }] }) } }, shows: ['取り込み完了: 1 件 / スキップ 1 件'] }),
  open(`${LIST}/import`, { files: { file: { filename: 'x.json', type: 'application/json', content: '{oops' } }, status: 400, shows: ['JSON が壊れています'] }), open(`${LIST}/import`, { files: { file: { filename: '', type: 'application/octet-stream', content: '' } }, status: 400, shows: ['ファイルを選んでください'] }), open(`${LIST}/import`, { files: { file: { filename: 'x.json', type: 'application/json', content: '{}' } }, status: 400, shows: ['配列が見つかりません'] }),
  open(`${LIST}/export`, { form: { ids: ['3', '1'] }, shows: ['"version":1', 'https://b.test/3","title"'], hides: ['many.test'] }), open(`${LIST}/export`, { form: {}, shows: ['many.test'] }),

  both('POST', '/api/bookmarks/from-url', { url: 'https://b.test/3' }, { path: `${LIST}/add`, form: { url: ' https://b.test/3 ' }, shows: ['もう登録してあります'] }),
  both('POST', '/api/bookmarks/from-url', { url: 'ftp://x' }, { path: `${LIST}/add`, form: { url: 'ftp://x' }, status: 400, shows: ['http/https'] }),
  both('POST', '/api/bookmarks/1/resummarize', undefined, { path: `${LIST}/1/resummarize`, form: {}, from: `${LIST}?open=1` }), allJobsDone, open(`${LIST}?open=1`, { shows: ['新しい要約', '新しい分類'] }),
  both('POST', '/api/bookmarks/101/resummarize', undefined, { path: `${LIST}/101/resummarize`, form: {}, status: 404, shows: ['html file missing'] }),
  both('POST', '/api/bookmarks/3/wordcloud', undefined, { path: `${LIST}/3/cloud`, form: {}, from: `${LIST}?sort=title_asc&open=3`, shows: ['id="bookmark-cloud"', 'value="title_asc" selected'] }), allJobsDone,
  open(`${LIST}?open=3&cloud=1`, { shows: ['class="word s9 "', '隠した語', '&lt;b&gt;</a>'], hides: ['除いた語', '抽出中'] }), open(`${LIST}?open=1&cloud=1`, { shows: ['まだありません'], hides: ['class="word '] }),
  both('POST', '/api/bookmarks/1/reparse', {}, { path: `${LIST}/1/tabula`, form: {}, shows: ['登録済み — Tabulaで開く', '/tabula/'] }),

  both('POST', '/api/stopwords', { word: '隠した語' }, { path: '/ui/words/hide', form: { word: '隠した語' }, from: `${LIST}?open=3&cloud=1`, shows: ['以後の表示から除きました', 'GPU'], hides: ['title="重み 40'] }),
  both('POST', '/api/dictionary', { term: 'GPU' }, { path: '/ui/words/dictionary', form: { word: ' GPU ' }, from: `${LIST}?open=3`, shows: ['辞書に登録しました'] }), both('POST', '/api/dictionary', { term: 'GPU' }, { path: '/ui/words/dictionary', form: { word: 'GPU' }, from: `${LIST}?open=3`, shows: ['もう辞書にあります'] }),
  both('POST', '/api/push/subscribe', { endpoint: 'https://push.test/2', keys: { p256dh: 'p', auth: 'q' }, userAgent: 'parity' }, { path: '/ui/settings/notices/add', form: { endpoint: 'https://push.test/2', p256dh: 'p', auth: 'q' }, shows: ['有効にしました', 'parity'] }),
  both('POST', '/api/push/subscribe', {}, { path: '/ui/settings/notices/add', form: { endpoint: '', p256dh: '', auth: '' }, status: 400 }), both('DELETE', '/api/push/subscriptions/1', undefined, { path: '/ui/settings/notices/1/remove', form: {}, shows: ['解除しました'] }),
  open('/ui/notes', { shows: ['data-load="/ui/notes/content"'] }),
];

const scenario = (name, env, more) => ({
  name,
  setup: async () => {
    const [llm, tabula] = [await startFakeApi(), await startTabula()];
    const outside = await startOutside((base) => ({
      '/page': (_req, res) => res.writeHead(200, { 'content-type': 'text/html' }).end(`<title>取ってきた ${base}</title>${replyMark(SUMMARY)}`),
    }));
    const added = outside ? [both('POST', '/api/bookmarks/from-url', { url: `${outside.base}/page` }, { path: `${LIST}/add`, form: { url: `${outside.base}/page` }, shows: ['追加しました', '取ってきた'] }), allJobsDone] : [];
    return {
      requests: more(added), env: env(tabula.base), seed: seedWith(llm), check: () => [...llm.unpaired(), ...outside?.check() ?? []],
      stop: async () => { llm.close(); tabula.stop(); await outside?.stop(); },
    };
  },
});

const local = scenario('', (base) => ({ MEMORIA_TABULA_URL: base }), (added) => [...LOOKING, ...CHANGING, ...added, open('/ui/notes/content', { shows: ['src="/tabula/?embedded=memoria"'] })]);
export const setup = local.setup;
export const variants = [
  scenario('shared-notes', (base) => ({ MEMORIA_TABULA_MODE: 'shared', TABULA_URL: base, TABULA_PUBLIC_URL: 'https://tabula.test/', TABULA_READ_TOKEN: 'read' }), () => [
    open('/ui/notes/content?q=x', { shows: ['共有の &lt;i&gt;記事', 'src="/ui/notes/p-1/text"', 'https://tabula.test/#page=p-1', 'offset=20', '2026/1/2 12:04:05'] }), open('/ui/notes/p-1/text', { shows: ['<p>記事の本文</p>'] }), both('GET', '/api/tabula/pages/a.b', undefined, { path: '/ui/notes/a.b/text', status: 400 }),
  ]),
  scenario('no-tabula', () => ({}), () => [both('GET', '/api/tabula', undefined, { path: '/ui/notes/content', status: 502, shows: ['id="failure"'] })]),
];
