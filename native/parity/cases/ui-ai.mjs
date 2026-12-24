// 画面: AI の 6 個 (おすすめ・AI 記事・記事ネタ・AI アドバイス・更新クローラー・トレンド)。同じ操作を Node 版は API へ、C++ 版はフォームで送り、終わりの DB が同じことを確かめる
import { once } from 'node:events';
import { createServer } from 'node:http';
import { text } from 'node:stream/consumers';

import { startActio } from '../lib/fake-actio.mjs';
import { NO_CLAUDE, replyMark, saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';
import { startOutside } from '../lib/outside.mjs';
import { both, open, fixRow as fixScreenRow } from '../lib/screens.mjs';
import { allJobsDone } from '../lib/waiting.mjs';

const [RECOMMEND, ARTICLES, SEEDS, ADVICE, RELEASES, SETTINGS, TRENDS] = ['recommend', 'articles', 'seeds', 'advice', 'releases', 'releases/settings', 'trends'].map((name) => `/ui/ai/${name}`);
const DAY = '2026-01-02';
const PAGE = '<html><head><title>保存する頁</title></head><body><p>本文です</p></body></html>';
const FEED = `<rss><channel><title>x</title><item><title>2.0 &lt;b&gt;</title><link>https://rel.test/2</link><pubDate>Fri, 02 Jan 2026 03:04:05 GMT</pubDate><description>${'変更点。'.repeat(60)} ${replyMark('- **まとめ**\n- [悪い](javascript:alert(1))')}</description></item></channel></rss>`;

const recommended = (base) => [
  { title: 'おすすめ <b>', url: `${base}/page?a=1&b=2`, why: '詰まりを <i>ほどく</i>', expected_value: '次の手', axis: 'stagnation', agent_kinds: ['news', 'games_apps', 'x<'] },
  { title: '', url: 'javascript:alert(1)', axis: 'news_antenna', agent_kinds: [] }, { title: 'もう保存した', url: 'https://saved.test/', agent_kinds: ['bookmarks'] }, { title: '前に断った', url: 'https://refused.test/' }, { title: '断るもの', url: 'https://no.test/"x"', why: 'x' },
];
const TAGS = { cpp: { category: '言語', value: 'C++' }, memoria: { category: 'プロジェクト', value: 'Memoria' }, odd: { category: '知らない', value: '<b>札</b>' }, colon: { category: '内容タイプ', value: 'a:b' } };
const SOURCES = JSON.stringify([{ kind: 'git_commit', ref: 'abc<1>', repo: 'Memoria' }, {}, ...Array.from({ length: 9 }, (_, index) => ({ ref: `r${index}` }))]);
const source = (id, more) => ({ id, name: `名前 ${id}`, kind: 'rss', url: `https://${id}.test/`, notesUrlTemplate: null, includePattern: null, enabled: true, ...more });
const releases = (base, sources) => ({ defaultsVersion: 1, enabled: true, refreshHour: 6, versionsPerSource: 5, sources: sources ?? [source('feed', { name: 'フィード <b>', url: `${base}/feed.xml` }), source('off', { kind: 'github_tags', url: 'https://github.com/o/r', notesUrlTemplate: 'https://n.test/{tag}', includePattern: '^v"\\d+', enabled: false })] });
const DIGEST = (base) => ({ date: null, generatedAt: '2026-01-02T03:04:05.000Z', sources: [
  { sourceId: 'feed', sourceName: 'フィード <b>', sourceKind: 'rss', url: `${base}/feed.xml`, entries: [{ version: '1.9', url: 'https://rel.test/1', publishedAt: null, summaryJa: '前の `まとめ`', summarizedAt: 'x' }, { version: '1.8', url: 'https://rel.test/0', publishedAt: '2025-12-31T00:00:00Z', summaryJa: '', summarizedAt: 'x' }], fetchedAt: '2026-01-02T03:04:05.000Z', error: null },
  { sourceId: 'gone', sourceName: '外したもの', sourceKind: 'html', url: 'https://gone.test/', entries: [], fetchedAt: '2026-01-02T03:04:05.000Z', error: '読めません <x>' },
] });

const insert = (db, table, rows) => {
  for (const row of rows) db.prepare(`INSERT INTO ${table} (${Object.keys(row).join(', ')}) VALUES (${Object.keys(row).map(() => '?').join(', ')})`).run(...Object.values(row));
};
const seedWith = (llm, base) => (db) => {
  saveSettings(db, { ...NO_CLAUDE, ...Object.fromEntries(['article_write', 'article_tags', 'ai_advice', 'release_summarize'].map((task) => [`llm.${task}.provider`, 'gamma'])), 'llm.gamma.base_url': `${llm.base}/scripted/v1`, 'release_watch.config': JSON.stringify(releases(base)), 'release_watch.latest_digest': JSON.stringify(DIGEST(base)) });
  insert(db, 'recommendation_runs', [{ started_at: '2026-01-01 00:00:00', finished_at: '2026-01-01 00:12:00', status: 'done', result_count: 5, duration_ms: 720_000, results_json: JSON.stringify(recommended(base)) }]);
  insert(db, 'bookmarks', [{ url: 'https://saved.test/', title: '保存済み', html_path: '', status: 'done' }]);
  insert(db, 'recommendation_not_useful', [{ stable_key: 'k', title: '前に <断った>', url: 'https://refused.test/', reason: '基準 <b>' }]);
  const article = { body_md: '本文', origin: 'digest', for_date: DAY, created_at: '2026-01-03T00:00:00.000Z' };
  insert(db, 'ai_articles', [
    { ...article, title: '題名 <script>alert(1)</script>', body_md: '# 見出し\n\n<script>alert(2)</script> [悪い](javascript:alert(3)) **太字**', source_refs: SOURCES, tags: JSON.stringify([TAGS.memoria, TAGS.cpp, TAGS.odd]) },
    { ...article, title: '依頼した記事', origin: 'requested', for_date: null, tags: JSON.stringify([TAGS.cpp, TAGS.colon]), source_refs: '{壊れた', note_id: 'n' },
    ...Array.from({ length: 33 }, (_, index) => ({ ...article, title: `古い記事 ${index}`, for_date: '2025-12-31', created_at: `2025-12-31T00:${String(index).padStart(2, '0')}:00.000Z` })),
  ]);
  insert(db, 'ai_article_seeds', [
    { title: 'ネタ <b>', summary: `要約 ${replyMark(`# 書いた記事\n\n本文 ${replyMark([TAGS.cpp])}`)}`, angle: '角度 & 見方', source_refs: SOURCES, for_date: DAY, status: 'pending', created_at: '2026-01-04T00:00:00Z' },
    { title: '却下するネタ', status: 'pending', created_at: '2026-01-03T00:00:00Z' }, { title: '前に却下した', status: 'dismissed', created_at: '2026-01-02T00:00:00Z' },
  ]);
  insert(db, 'activity_events', [{ occurred_at: new Date(Date.now() - 7_200_000).toISOString().slice(0, 19).replace('T', ' '), kind: 'git_commit', source: 'r', content: `助言 ${replyMark('## 助言 <x>')}`.slice(0, 119) }]);
};

const notUseful = { title: '断るもの', url: 'https://no.test/"x"', reason: '同じ趣旨は不要' };
const recommendations = (base) => [
  open(RECOMMEND, { shows: ['おすすめ &lt;b&gt;</a>', '停滞打開', '不足補間', 'ゲーム/アプリ', 'x&lt;', '詰まりを &lt;i&gt;', 'もう保存した', '✓ ブックマークに保存済み', '最終: 2026/1/1 9:12:00 / 12 分 / 5 件', '4 件', '基準 &lt;b&gt;', '<span>javascript:alert(1)</span>', '💡 ヘルプ'], hides: ['前に断った', 'href="javascript:', 'data-refresh="5"'] }),
  both('POST', '/api/visits/bookmark', { urls: [`${base}/page?a=1&b=2`] }, { path: `${RECOMMEND}/save`, form: { url: `${base}/page?a=1&b=2` }, shows: ['保存しました'] }), both('POST', '/api/visits/bookmark', { urls: ['https://saved.test/'] }, { path: `${RECOMMEND}/save`, form: { url: 'https://saved.test/' }, shows: ['もう登録してあります'] }),
  both('POST', '/api/visits/bookmark', { urls: ['javascript:alert(1)'] }, { path: `${RECOMMEND}/save`, form: { url: 'javascript:alert(1)' }, status: 400, shows: ['保存できませんでした'] }),
  open(`${RECOMMEND}/not-useful?url=${encodeURIComponent(notUseful.url)}`, { shows: ['popup-box', '断るもの', 'value="https://no.test/&quot;x&quot;"', '同じ趣旨の提案は不要。</textarea>'] }), open(`${RECOMMEND}/not-useful`, { form: { ...notUseful, reason: ' ' }, status: 400, shows: ['判断基準を入力してください'] }),
  both('POST', '/api/recommendations/not-useful', notUseful, { path: `${RECOMMEND}/not-useful`, form: { ...notUseful, reason: ` ${notUseful.reason} ` }, shows: ['参考にならないリストに入れました', '同じ趣旨は不要', '3 件'] }),
  both('POST', '/api/recommendations/not-useful', { ...notUseful, url: 'x' }, { path: `${RECOMMEND}/not-useful`, form: { ...notUseful, url: 'x' }, status: 400 }), allJobsDone,
  { screen: { path: `${RECOMMEND}/run`, form: { force: '1', confirm: 'やり直しますか？' }, shows: ['はい'] }, note: '確かめるまで始めない' },
  both('POST', '/api/recommendations/run', { force: false }, { path: `${RECOMMEND}/run`, form: { force: '' }, shows: ['分析を始めました'] }), { path: '/api/recommendations', until: (body) => body.running === false, rewrite: (body) => body.replace(/"duration_ms":\d+/g, '"duration_ms":0') },
];

const tag = ({ category, value }) => `tag=${encodeURIComponent(`${category}:${value}`)}`;
const LOOKING = [
  open(ARTICLES, { shows: ['題名 &lt;script&gt;', '📝 依頼 · 2026/1/3 生成 · 📓 Tabula に登録済み', '🌅 ダイジェスト · 対象 2026-01-02', '30 / 35 件表示中', 'もっと表示 (残り 5 件)', '🎲', '&lt;b&gt;札&lt;/b&gt;', 'tag other'], hides: ['<script>alert', '選択中'] }),
  open(`${ARTICLES}?offset=30`, { shows: ['35 / 35 件表示中'], hides: ['もっと表示'] }), open(`${ARTICLES}?${tag(TAGS.cpp)}`, { shows: ['選択中', 'C++ ✕', '2 / 2 件表示中', '🎲 C++', 'クリア'] }), open(`${ARTICLES}?${tag(TAGS.colon)}&${tag(TAGS.cpp)}`, { shows: ['依頼した記事', 'a:b ✕'], hides: ['題名 &lt;script'] }),
  open(`${ARTICLES}?from=2026-01-01&to=2026-01-05`, { shows: ['value="2026-01-01"', '1 / 1 件表示中'] }), open(`${ARTICLES}?from=2027-01-01`, { shows: ['条件に合う記事がありません'] }), open(`${ARTICLES}?find=${encodeURIComponent('c+')}`, { shows: ['id="found-tags"><div class="tags">'] }), open(`${ARTICLES}?find=none`, { shows: ['該当するタグはありません'] }),
  open(`${ARTICLES}?open=1`, { shows: ['<b>太字</b>', '&lt;script&gt;alert(2)', 'Memoria · git_commit · abc&lt;1&gt;', '>source<', 'r5', '/api/ai/articles/1/export.md', '📓 Tabula に登録<'], hides: ['href="javascript:', '>r6<'] }), open(`${ARTICLES}?open=2`, { shows: ['登録し直して開く'] }), both('GET', '/api/ai/articles/999', undefined, { path: `${ARTICLES}?open=999`, shows: ['class="detail" hidden'] }),
  open(SEEDS, { shows: ['ネタ &lt;b&gt;', 'アングル: 角度 &amp; 見方', '対象 2026-01-02 · 2026/1/4', '2 件。'], hides: ['前に却下した'] }), open(ADVICE, { shows: ['まだ助言がありません', '✨ 今すぐ書かせる'] }),
];
const CHANGING = [
  both('POST', '/api/ai/articles/1/transcribe', {}, { path: `${ARTICLES}/1/tabula`, form: { x: '1' }, shows: ['Tabula で開く ↗</a>', '登録し直して開く'] }), both('POST', '/api/ai/articles/999/transcribe', {}, { path: `${ARTICLES}/999/tabula`, form: { x: '1' }, status: 404 }),
  { screen: { path: `${SEEDS}/2/dismiss`, form: { confirm: '却下しますか？' }, shows: ['はい'] }, note: '確かめるまで却下しない' }, both('POST', '/api/ai/seeds/2/dismiss', {}, { path: `${SEEDS}/2/dismiss`, form: { x: '1' }, shows: ['却下しました', '1 件。'] }), both('POST', '/api/ai/seeds/99/dismiss', {}, { path: `${SEEDS}/99/dismiss`, form: { x: '1' }, status: 404 }),
  both('POST', '/api/ai/seeds/1/request', {}, { path: `${SEEDS}/1/write`, form: { x: '1' }, shows: ['記事にしました', '記事ネタはまだありません'] }), both('POST', '/api/ai/seeds/x/request', {}, { path: `${SEEDS}/x/write`, form: { x: '1' }, status: 400 }), open(ARTICLES, { shows: ['書いた記事'] }),
  both('POST', '/api/ai/advice/run-now', {}, { path: `${ADVICE}/write`, form: { x: '1' }, shows: ['AIアドバイスを書きました', '助言 &lt;x&gt;', '↻ 今すぐ書き直す'] }),
];

const watching = (base) => {
  const [feed, off] = releases(base).sources;
  const put = (more, sources, screen) => both('PUT', '/api/release-watch/config', { ...releases(base), ...more, sources }, screen);
  const fields = { name: ' 新しい ', kind: 'github_releases', url: ' https://github.com/a/b ', notes: '', pattern: '' };
  const added = source('source-00000000-0000-4000-8000-000000000000', { name: '新しい', kind: 'github_releases', url: 'https://github.com/a/b', enabled: false });
  const edited = { ...off, name: '直した', kind: 'html', url: 'https://x.test/', notesUrlTemplate: null, includePattern: 'v1', enabled: true };
  const editing = { name: '直した', kind: 'html', url: 'https://x.test/', notes: ' ', pattern: 'v1', enabled: '1' };
  return [
    open(RELEASES, { shows: ['サイトごとの更新だけ', 'フィード &lt;b&gt;', '最新', '1.9</a>', '<code>まとめ</code>', '2025/12/31', '公式ページ (AI 抽出)', '⚠ 読めません &lt;x&gt;', 'まだ取得していません'] }),
    both('POST', '/api/release-watch/refresh?source=feed', undefined, { path: `${RELEASES}/refresh`, form: { source: 'feed' }, shows: ['更新しました', '2.0 &amp;lt;b&amp;gt;</a>', '<b>まとめ</b>'], hides: ['href="javascript:'] }), both('POST', '/api/release-watch/refresh?source=gone', undefined, { path: `${RELEASES}/refresh`, form: { source: 'gone' }, status: 404, shows: ['もう監視していません'] }),
    open(SETTINGS, { shows: ['監視するサイト (2)', '休み', 'value="6"', 'フィード &lt;b&gt;'] }), open(`${SETTINGS}?source=off`, { shows: ['value="github_tags" selected', 'value="https://n.test/{tag}"', 'value="^v&quot;\\d+"', '{tag} と {version}', '監視をやめる'] }), open(`${SETTINGS}?source=new`, { shows: ['サイトを追加', 'value="github_releases" selected'], hides: ['監視をやめる'] }), open(`${SETTINGS}?source=none`, { shows: ['class="detail" hidden'] }),
    put({ enabled: false, refreshHour: 23, versionsPerSource: 10 }, [feed, off], { path: SETTINGS, form: { hour: '23', versions: '10' }, shows: ['保存しました', 'value="23"'] }), put({ refreshHour: 24 }, [feed, off], { path: SETTINGS, form: { enabled: '1', hour: '24', versions: '5' }, status: 400, shows: ['巡回する時刻は 0〜23'] }), put({ versionsPerSource: null }, [feed, off], { path: SETTINGS, form: { enabled: '1', hour: '6', versions: '' }, status: 400, shows: ['版の数は 1〜10'] }),
    put({}, [feed, off], { path: SETTINGS, form: { enabled: '1', hour: '6', versions: '5' } }), put({}, [feed, edited], { path: `${SETTINGS}/sources/off/save`, form: editing, shows: ['保存しました', '直した', 'value="v1"'] }),
    ...[['name', ' ', '名前を 80 文字'], ['kind', 'github_tags', 'URL が正しくありません'], ['pattern', '(', '正規表現が正しくありません'], ['notes', 'x', 'リリースノートの URL']].map(([name, value, message]) => put({}, [feed, { ...edited, ...({ name: { name: '' }, kind: { kind: value }, pattern: { includePattern: value }, notes: { notesUrlTemplate: 'ftp://x/' } })[name] }], { path: `${SETTINGS}/sources/off/save`, form: { ...editing, [name]: name === 'notes' ? 'ftp://x/' : value }, status: 400, shows: [message, '」: '] })),
    put({}, [feed, edited, added], { path: `${SETTINGS}/sources/new/save`, form: fields, shows: ['監視するサイト (3)', '新しい', 'sources/source-'] }), { screen: { path: `${SETTINGS}/sources/off/delete`, form: { confirm: '外しますか？' }, shows: ['はい'] }, note: '確かめるまで外さない' },
    put({}, [feed, added], { path: `${SETTINGS}/sources/off/delete`, form: { x: '1' }, from: `${SETTINGS}?source=off`, shows: ['外しました', '監視するサイト (2)'] }), open(`${SETTINGS}/sources/off/delete`, { form: { x: '1' }, status: 404, shows: ['もう設定にありません'] }),
  ];
};

const OVERVIEW = {
  lastCrawledAt: '2026-01-02T03:04:05Z', crossHits: [{ title: '話題 <b>', sources: [{ name: 'A' }, { name: 'B' }] }],
  genres: [{ genre: 'tech', label: '技術', highlights: [{ title: '新しい <物>', url: 'https://t.test/?a&b', sourceName: 'サイト', rank: 3, reasons: ['new', 'up', 'cross'] }, { title: '悪い', url: 'javascript:1', sourceName: 'x', rank: 1, reasons: [] }] }],
};
/** Tabula と Tendentia の代わり */
async function startServices() {
  const server = createServer(async (req, res) => {
    const body = await text(req);
    const answer = req.url.startsWith('/api/trend-crawler/') ? { overview: OVERVIEW } : { note: { id: 'n-1', title: JSON.parse(body).bundle.note.title }, url: 'http://127.0.0.1:1/x' };
    res.writeHead(200, { 'content-type': 'application/json' }).end(JSON.stringify(answer));
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return { base: `http://127.0.0.1:${server.address().port}`, stop: () => { server.closeAllConnections(); server.close(); } };
}
const TRENDING = [
  open(TRENDS, { shows: ['data-load="/ui/ai/trends/summary"'] }), open(`${TRENDS}/summary`, { shows: ['話題 &lt;b&gt;', 'A · B', '技術', '新しい &lt;物&gt;</a>', '複数サイト', '新登場', '急上昇', 'サイト 3位', '<span>悪い</span>', 'Tendentia で開く ↗'], hides: ['href="javascript:'] }),
];

export const ownSettings = ['release_watch.config'];
export async function setup() {
  const [llm, services, actio] = [await startFakeApi(), await startServices(), await startActio({ tasks: [] })];
  const outside = await startOutside(() => ({ '/page': (_, res) => res.writeHead(200, { 'content-type': 'text/html' }).end(PAGE), '/feed.xml': (_, res) => res.writeHead(200, { 'content-type': 'text/xml' }).end(FEED) }));
  if (!outside) throw new Error('偽の Web サーバの番地が要ります (lib/outside.mjs)');
  return {
    requests: [...LOOKING, ...recommendations(outside.base), ...CHANGING, ...watching(outside.base), ...TRENDING], seed: seedWith(llm, outside.base),
    env: { MEMORIA_TABULA_URL: services.base, TENDENTIA_URL: services.base, ACTIO_URL: actio.base }, check: () => [...llm.unpaired(), ...outside.check()],
    stop: async () => { llm.close(); services.stop(); await actio.stop(); await outside.stop(); },
  };
}
export const variants = [
  { name: 'empty', seed: (db) => saveSettings(db, { ...NO_CLAUDE, 'llm.recommendation_agent.provider': 'algorithm' }), requests: [
    open(RECOMMEND, { shows: ['AI が設定されていません'], hides: ['いま生成 ('] }), both('POST', '/api/recommendations/run', { force: false }, { path: `${RECOMMEND}/run`, form: { force: '' }, status: 400 }), open(ARTICLES, { shows: ['まだ AI 記事がありません'] }), open(SEEDS, { shows: ['記事ネタはまだありません'] }),
    both('POST', '/api/ai/advice/run-now', {}, { path: `${ADVICE}/write`, form: { x: '1' }, status: 500 }), open(RELEASES, { shows: ['まだ巡回していません'] }), open(`${TRENDS}/summary`, { shows: ['TENDENTIA_URL'], hides: ['で開く'] }),
  ] },
];

/** 足した相手の id は乱数。掛かった時間は毎回違う */
export function fixRow(table, row) {
  if (table === 'recommendation_runs') return { ...row, duration_ms: row.duration_ms === null ? null : 0 };
  if (table === 'app_settings' && row.value?.includes('source-')) return { ...row, value: row.value.replace(/source-[0-9a-f-]{36}/g, 'source-<id>') };
  return fixScreenRow(table, row);
}
