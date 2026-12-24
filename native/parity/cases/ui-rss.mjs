// 画面: ニュース (まとめ・記事・フィード・興味テーマ・設定)。同じ操作を Node 版は API へ、C++ 版はフォームで送り、終わりの DB が同じことを確かめる
import { replyMark, saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';
import { startOutside } from '../lib/outside.mjs';
import { both, open } from '../lib/screens.mjs';

export { fixRow } from '../lib/screens.mjs';

const NEWS = '/ui/rss';
const [DISCOVER, LATEST, STARRED, FEEDS, INTERESTS, SETTINGS] = ['discover', 'latest', 'starred', 'feeds', 'interests', 'settings'].map((name) => `${NEWS}/${name}`);
const MANY = 70;		// 1 回に出す数 (60) より多く
const NOW = Date.now();
const hoursAgo = (hours) => new Date(NOW - hours * 3_600_000).toISOString();

const feedOf = (title) => `<rss><channel><title>${title}</title><item><title>取ってきた &lt;記事&gt;</title><link>https://s.test/new</link><pubDate>${new Date(NOW - 7_200_000).toUTCString()}</pubDate></item></channel></rss>`;
const SITE = `<html><head><title>サイト</title><link rel="alternate" type="application/rss+xml" href="/found.xml" title="見つけたもの"><link rel="alternate" type="application/rss+xml" href="/feed.xml"></head><body>${'x'.repeat(600)}</body></html>`;
const send = (body, type) => (_, res) => res.writeHead(200, { 'content-type': type }).end(body);
const pages = () => ({
  '/feed.xml': send(feedOf('フィード <b>'), 'application/rss+xml'), '/found.xml': send(feedOf('見つけたもの'), 'application/rss+xml'), '/added.xml': send(feedOf('足したもの'), 'application/rss+xml'), '/site': send(SITE, 'text/html'), '/plain': send('<html><body>何も無い</body></html>', 'text/html'),
  '/article': send(`<html><body><p>${'記事の中身。'.repeat(60)} ${replyMark('要約の <文>')}</p></body></html>`, 'text/html; charset=utf-8'),
});

const TREND = JSON.stringify({ approx_traffic: '2000+ <', news: [{ title: '関連 <1>', url: 'https://n.test/?a&b', source: '新聞' }, { title: '悪い', url: 'javascript:1', source: 'x' }, { title: '3', url: 'https://n.test/3', source: '' }, { title: '4 本目は出さない', url: 'https://n.test/4', source: '' }] });
const seedWith = (llm, base) => (db) => {
  saveSettings(db, { ...Object.fromEntries(['rss_score', 'rss_summarize', 'rss_digest'].map((task) => [`llm.${task}.provider`, 'gamma'])), 'llm.gamma.base_url': `${llm.base}/scripted/v1`, 'rss.auto_score': '0', 'rss.enabled': '0' });
  const feed = db.prepare("INSERT INTO rss_feeds (id, url, kind, title, category, enabled, last_status, last_error, last_fetched_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)");
  feed.run(1, `${base}/feed.xml`, 'rss', '新聞 <b>', '技術 & 科学', 1, 'ok', null, '2025-01-01 00:00:00');
  feed.run(2, 'https://trends.test/', 'google_trends', null, null, 0, 'error', '読めません <x>', '2025-01-01 00:00:00');
  feed.run(3, 'https://gone.test/', 'hatena', '消すもの', null, 0, null, null, null);
  const article = db.prepare("INSERT INTO rss_articles (id, feed_id, guid, url, title, summary, meta_json, published_at, ai_score, ai_reason, ai_matched, ai_status, ai_summary, starred, read_at, fetched_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, '2025-01-01 00:00:00')");
  article.run(1, 1, 'g1', `${base}/article`, `点の高い <記事> ${replyMark('{"score":0.55,"matched":"","reason":"直した理由"}')}`, '概要 & <b>', null, hoursAgo(3), 0.875, '理由 <i>', '合った <テーマ>', 'done', 'AI の要約 <x>', 0, null);
  article.run(2, 2, 'g2', 'javascript:alert(1)', '急上昇の語', null, TREND, hoursAgo(5), 0.5, null, null, 'done', null, 1, '2025-01-01 00:00:00');
  article.run(3, 2, 'g3', 'https://t.test/', '壊れた飾り', null, '{', null, 0.1, null, null, 'done', null, 0, null);
  article.run(4, 3, 'g4', 'https://t.test/4', '採点待ちのもの', null, null, hoursAgo(1), null, null, null, 'pending', null, 0, null);
  article.run(5, 3, 'g5', 'https://t.test/5', '飛ばしたもの', null, null, hoursAgo(2), null, null, null, 'skip', null, 0, null);
  for (let index = 0; index < MANY; index += 1) article.run(100 + index, 1, `m${index}`, `https://m.test/${index}`, `古い記事 ${index}`, null, null, hoursAgo(100 + index), null, null, null, 'skip', null, 0, null);
  db.exec("INSERT INTO rss_interests (id, label, prompt, weight, enabled, created_at) VALUES (1, 'グラフィックス <b>', '描画の話 & 図', 1.5, 1, '2026-01-01 00:00:00'), (2, '使わない', 'y', 0.25, 0, '2026-01-02 00:00:00')");
  db.prepare("INSERT INTO rss_digests (date, content, created_at) VALUES ('2025-01-01', ?, '2025-01-01 00:00:00')").run('# まとめ\n- **太字** [外](https://o.test/) [悪い](javascript:1)\n<script>x</script>');
};

const READING = [
  open(NEWS, { shows: ['2025/1/1 (水)', '<b>太字</b>', 'href="https://o.test/"', '&lt;script&gt;', '↻ 作り直す', 'sub-tab active" href="/ui/rss"'], hides: ['href="javascript:'] }),
  open(DISCOVER, { shows: ['★ 88', '★ 50', '★ 10', '採点待ち', '点の高い &lt;記事&gt;', '新聞 &lt;b&gt; · 3時間前', '合った &lt;テーマ&gt;', '概要 &amp; &lt;b&gt;', '🧠 AI の要約 &lt;x&gt;', '💡 理由 &lt;i&gt;', '🔥 2000+ &lt; 検索', '関連 &lt;1&gt;</a>', '<span>悪い</span>', '⭐ 外す', '既読を外す', 'mark-read', 'もっと表示', 'offset=60'], hides: ['4 本目', 'href="javascript:', '古い記事 69'] }),
  open(`${DISCOVER}?offset=60`, { shows: ['古い記事 69'], hides: ['もっと表示', '点の高い'] }), open(`${LATEST}?offset=x`, { shows: ['採点待ちのもの'] }), open(`${LATEST}?offset=900`, { shows: ['id="news"'], hides: ['まだ記事がありません'] }), open(STARRED, { shows: ['急上昇の語', '📈 トレンド'], hides: ['点の高い'] }),
];
const press = (id, action, value, view, more = {}) => ({ path: `${NEWS}/articles/${id}/${action}`, form: { view, offset: '0', value }, ...more });
const PRESSING = [
  both('POST', '/api/rss/articles/1/star', { starred: true }, press(1, 'star', '1', 'discover', { shows: ['点の高い', '⭐ 外す'] })), both('POST', '/api/rss/articles/2/star', { starred: false }, press(2, 'star', '0', 'starred', { shows: ['点の高い', 'href="/ui/rss/starred"'], hides: ['急上昇の語'] })), both('POST', '/api/rss/articles/999/star', { starred: true }, press(999, 'star', '1', 'x', { status: 404 })),
  both('POST', '/api/rss/articles/1/read', { read: true }, press(1, 'read', '1', 'latest', { shows: ['card news read'] })), both('POST', '/api/rss/articles/2/read', { read: false }, press(2, 'read', '0', 'latest')), both('POST', '/api/rss/articles/169/read', { read: true }, press(169, 'read', '1', 'discover', { form: { view: 'discover', offset: '60', value: '1' }, shows: ['id="article-169" class="card news read"'], hides: ['点の高い'] })),
  both('POST', '/api/rss/articles/1/score', {}, press(1, 'score', '1', 'discover', { shows: ['★ 55', '💡 直した理由', '新聞 &lt;b&gt;', '一覧へ戻る'], hides: ['急上昇の語'] })), both('POST', '/api/rss/articles/1/summarize', {}, press(1, 'summarize', '1', 'latest', { shows: ['🧠 要約の &lt;文&gt;'] })), both('POST', '/api/rss/articles/999/summarize', {}, press(999, 'summarize', '1', 'latest', { status: 404 })),
  both('POST', '/api/rss/digest', {}, { path: `${NEWS}/digest`, form: { x: '1' }, shows: ['ダイジェストを作りました'] }), both('POST', '/api/rss/discord-post', {}, { path: `${SETTINGS}/discord`, form: { x: '1' }, status: 502 }),
  { screen: { path: `${SETTINGS}/discord`, form: { confirm: '投稿しますか？' }, shows: ['はい'] }, note: '確かめるまで投稿しない' },
];

/** 裏で取りに行くものを待つ */
const settled = { path: '/api/rss/feeds', note: '取り終わるまで待つ', until: ({ items }) => items.every((feed) => !feed.enabled || feed.last_status) };
const feeds = (base) => [
  open(FEEDS, { shows: ['登録済みのフィード (3)', '技術 &amp; 科学', '未分類', '⚠ 読めません &lt;x&gt;', '休み', '未取得', '新聞 &lt;b&gt;', '年前に取得'], hides: ['data-refresh="4"'] }),
  open(`${FEEDS}/add`, { form: { url: ' ' }, status: 400, shows: ['フィードの URL を入力してください'] }), both('POST', '/api/rss/feeds', { url: 'x' }, { path: `${FEEDS}/add`, form: { url: 'x' }, status: 400, shows: ['http(s) の URL を入力してください'] }), both('POST', '/api/rss/feeds', { url: 'http://127.0.0.1/' }, { path: `${FEEDS}/add`, form: { url: 'http://127.0.0.1/' }, status: 400, shows: ['この端末やまわりの機械'] }),
  both('POST', '/api/rss/feeds', { url: `${base}/feed.xml` }, { path: `${FEEDS}/add`, form: { url: `${base}/feed.xml` }, status: 409, shows: ['もう登録してあります'] }), both('POST', '/api/rss/feeds', { url: `${base}/added.xml`, category: '足した' }, { path: `${FEEDS}/add`, form: { url: ` ${base}/added.xml `, category: ' 足した ' }, shows: ['登録しました。', '登録済みのフィード (4)', '足した'] }), settled,
  both('POST', '/api/rss/discover', { url: `${base}/site` }, { path: `${FEEDS}/find`, form: { site: `${base}/site` }, shows: ['見つけたもの</strong>', '登録済み</span>', 'found.xml', `value="${base}/site"`] }), both('POST', '/api/rss/discover', { url: `${base}/plain` }, { path: `${FEEDS}/find`, form: { site: `${base}/plain` }, shows: ['見つかりませんでした'] }),
  both('POST', '/api/rss/discover', { url: 'http://10.0.0.1/' }, { path: `${FEEDS}/find`, form: { site: 'http://10.0.0.1/' }, status: 400, shows: ['この端末やまわりの機械'] }), open(`${FEEDS}/find`, { form: { site: '' }, status: 400 }),
  both('POST', '/api/rss/feeds', { url: `${base}/found.xml`, kind: 'rss' }, { path: `${FEEDS}/add`, form: { url: `${base}/found.xml`, kind: 'rss', category: '' }, shows: ['登録済みのフィード (5)'] }), settled,
  both('PATCH', '/api/rss/feeds/1', { enabled: false }, { path: `${FEEDS}/1/enable`, form: { enabled: '0' }, shows: ['休みます', 'また取る'] }), both('PATCH', '/api/rss/feeds/1', { enabled: true }, { path: `${FEEDS}/1/enable`, form: { enabled: '1' }, shows: ['また取りに行きます'] }), both('PATCH', '/api/rss/feeds/99', { enabled: true }, { path: `${FEEDS}/99/enable`, form: { enabled: '1' }, status: 404 }),
  both('POST', '/api/rss/feeds/1/refresh', {}, { path: `${FEEDS}/1/refresh`, form: { x: '1' }, shows: ['フィード</strong>', 'たった今に取得'] }), both('POST', '/api/rss/feeds/99/refresh', {}, { path: `${FEEDS}/99/refresh`, form: { x: '1' }, status: 404 }), both('POST', '/api/rss/refresh', undefined, { path: `${NEWS}/refresh`, form: { x: '1' }, from: FEEDS, shows: ['取得しました: 3 フィード / 新着 0 件', '登録済みのフィード'] }),
  { screen: { path: `${FEEDS}/3/delete`, form: { confirm: '削除しますか？' }, shows: ['はい'] }, note: '確かめるまで消さない' }, both('DELETE', '/api/rss/feeds/3', undefined, { path: `${FEEDS}/3/delete`, form: { x: '1' }, shows: ['削除しました', '登録済みのフィード (4)'], hides: ['消すもの</strong>'] }), both('DELETE', '/api/rss/feeds/3', undefined, { path: `${FEEDS}/3/delete`, form: { x: '1' }, status: 404 }),
];

const settings = { enabled: false, poll_interval_minutes: 45, auto_score: true, auto_summarize: false, notify_enabled: true, min_score_notify: 0.35 };
const TUNING = [
  open(INTERESTS, { shows: ['登録済みのテーマ (2)', 'グラフィックス &lt;b&gt;', '×1.5', '描画の話 &amp; 図', 'また使う'] }), open(`${INTERESTS}/add`, { form: { label: 'x', prompt: ' ', weight: '1' }, status: 400, shows: ['どんな記事を見たいかを入力'] }),
  both('POST', '/api/rss/interests', { label: '新しい', prompt: '説明\n2 行目', weight: 0.5 }, { path: `${INTERESTS}/add`, form: { label: ' 新しい ', prompt: '説明\n2 行目', weight: '0.5' }, shows: ['追加しました', '登録済みのテーマ (3)', '×0.5'] }), both('POST', '/api/rss/interests', { label: '重みなし', prompt: 'x', weight: 1 }, { path: `${INTERESTS}/add`, form: { label: '重みなし', prompt: 'x', weight: '' } }),
  both('PATCH', '/api/rss/interests/2', { enabled: true }, { path: `${INTERESTS}/2/enable`, form: { enabled: '1' } }), both('PATCH', '/api/rss/interests/x', { enabled: true }, { path: `${INTERESTS}/x/enable`, form: { enabled: '1' }, status: 400 }), { screen: { path: `${INTERESTS}/2/delete`, form: { confirm: '削除しますか？' }, shows: ['はい'] }, note: '確かめるまで消さない' }, both('DELETE', '/api/rss/interests/2', undefined, { path: `${INTERESTS}/2/delete`, form: { x: '1' }, shows: ['削除しました'], hides: ['使わない'] }), both('DELETE', '/api/rss/interests/2', undefined, { path: `${INTERESTS}/2/delete`, form: { x: '1' }, status: 404 }),
  open(SETTINGS, { shows: ['ニュースの設定', '#news'] }), both('PATCH', '/api/rss/settings', settings, { path: SETTINGS, form: { poll_interval_minutes: '45', auto_score: '1', notify_enabled: '1', min_score_notify: '0.35' }, shows: ['保存しました', 'value="45"', 'value="0.35"'] }), open(SETTINGS, { form: { poll_interval_minutes: '', min_score_notify: '0.5' }, status: 400, shows: ['数で入力してください'] }),
];

export async function setup() {
  const llm = await startFakeApi();
  const outside = await startOutside(pages);
  if (!outside) throw new Error('偽の Web サーバの番地が要ります (lib/outside.mjs)');
  return { requests: [...READING, ...PRESSING, ...feeds(outside.base), ...TUNING], seed: seedWith(llm, outside.base), check: () => [...llm.unpaired(), ...outside.check()], stop: async () => { llm.close(); await outside.stop(); } };
}

/** まとめを作る・全部を採点し直す */
const made = {
  name: 'made',
  setup: async () => {
    const llm = await startFakeApi();
    return {
      seed: (db) => {
        saveSettings(db, { 'rss.enabled': '0', 'llm.rss_digest.provider': 'gamma', 'llm.rss_score.provider': 'gamma', 'llm.gamma.base_url': `${llm.base}/scripted/v1` });
        db.exec("INSERT INTO rss_feeds (id, url, title, enabled) VALUES (1, 'https://a.test/', '新聞', 0)");
        db.prepare("INSERT INTO rss_articles (feed_id, guid, url, title, fetched_at, published_at) VALUES (1, 'g', 'https://a.test/1', ?, ?, ?)").run(`記事 ${replyMark('# 作ったまとめ')}`, hoursAgo(1), hoursAgo(1));
      },
      requests: [open(NEWS, { shows: ['まだダイジェストがありません', '✨ ダイジェストを作る'] }), open(INTERESTS, { shows: ['興味テーマがまだありません'] }), both('POST', '/api/rss/digest', {}, { path: `${NEWS}/digest`, form: { x: '1' }, shows: ['ダイジェストを作りました', '作ったまとめ'] }), both('POST', '/api/rss/articles/1/score', {}, press(1, 'score', '1', 'latest', { status: 400, shows: ['採点できませんでした'] })),
        { screen: { path: `${INTERESTS}/rescore`, form: { confirm: 'やり直しますか？' }, shows: ['はい'] }, note: '確かめるまで始めない' }, both('POST', '/api/rss/rescore', {}, { path: `${INTERESTS}/rescore`, form: { x: '1' }, shows: ['裏で採点し直しています'] }), { path: '/api/rss/articles', until: ({ items }) => items.every((article) => article.ai_status !== 'pending') }],
      check: () => llm.unpaired(), stop: async () => llm.close(),
    };
  },
};
export const variants = [made, { name: 'empty', requests: [open(NEWS), both('POST', '/api/rss/digest', {}, { path: `${NEWS}/digest`, form: { x: '1' }, status: 400, shows: ['素材になる記事がありません'] }), open(DISCOVER, { shows: ['興味テーマを設定してください'] }), open(LATEST, { shows: ['まだ記事がありません'] }), open(STARRED, { shows: ['スターを付けた記事はまだありません'] }), open(FEEDS, { shows: ['フィードがまだありません'] })] }];
