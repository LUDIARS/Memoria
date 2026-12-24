// 見比べる画像の材料: AI・ニュース・買い物。中身は全部、作り物
import { once } from 'node:events';
import { createServer } from 'node:http';

import { NO_CLAUDE, saveSettings } from '../lib/fake-llm-api.mjs';

const now = Date.now();
const ago = (hours) => new Date(now - hours * 3_600_000).toISOString();
const insert = (db, table, rows) => {
  for (const row of rows) db.prepare(`INSERT INTO ${table} (${Object.keys(row).join(', ')}) VALUES (${Object.keys(row).map(() => '?').join(', ')})`).run(...Object.values(row));
};
const tag = (category, value) => ({ category, value });

const OVERVIEW = {
  lastCrawledAt: ago(2), crossHits: [{ title: '新しい GPU の発表', sources: [{ name: 'はてなブックマーク' }, { name: 'Hacker News' }] }],
  genres: [['tech', '技術'], ['game', 'ゲーム'], ['science', '科学']].map(([genre, label]) => ({ genre, label, highlights: [['見本の話題その 1', ['new']], ['見本の話題その 2', ['up', 'cross']], ['少し長い題名の、見本の話題その 3', ['cross']]].map(([title, reasons], index) => ({ title: `${label}: ${title}`, url: 'https://example.test/', sourceName: '見本のサイト', rank: index + 1, reasons })) })),
};
/** Tendentia の代わり */
export async function setup() {
  const server = createServer((_, res) => res.writeHead(200, { 'content-type': 'application/json' }).end(JSON.stringify({ overview: OVERVIEW })));
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return { env: { TENDENTIA_URL: `http://127.0.0.1:${server.address().port}` }, stop: async () => { server.closeAllConnections(); server.close(); } };
}

const source = (id, name, more) => ({ id, name, kind: 'github_releases', url: `https://github.com/sample/${id}`, notesUrlTemplate: null, includePattern: null, enabled: true, ...more });
const RELEASES = [source('engine', '見本のエンジン'), source('editor', '見本のエディタ', { kind: 'rss', url: 'https://editor.example.test/feed.xml' }), source('old', '休んでいるもの', { kind: 'html', url: 'https://old.example.test/', enabled: false })];
const releaseOf = ({ id, name, kind, url }, index) => ({ sourceId: id, sourceName: name, sourceKind: kind, url, fetchedAt: ago(5), error: index === 1 ? '2 つ目のページが読めませんでした (HTTP 503)' : null, entries: ['2.4.0', '2.3.1'].map((version, i) => ({ version, url, publishedAt: ago(48 + i * 300), summaryJa: `- **${version} の目玉**: 描画の待ち時間が短くなった\n- \`--fast\` を足した\n- 細かい不具合の直し`, summarizedAt: ago(5) })) });
const shop = (id, name, kind, more) => ({ id, name, kind, pageUrl: `https://${id}.example.test/`, searchUrlTemplate: null, shippingMode: 'in_store', flatShippingYen: null, enabled: true, ...more });
const SHOPS = [shop('market', '見本のスーパー', 'flyer'), shop('online', '見本のネット店', 'online', { searchUrlTemplate: 'https://online.example.test/search?q={query}', shippingMode: 'flat', flatShippingYen: 330 }), shop('sale', '見本の通販', 'sale', { shippingMode: 'page', enabled: false })];
const offer = (shopOf, title, priceYen, shippingYen, saleLabel = null) => ({ sourceId: shopOf.id, sourceName: shopOf.name, title, url: `${shopOf.pageUrl}item`, priceYen, shippingYen, totalYen: shippingYen === null ? null : priceYen + shippingYen, saleLabel });

export function seed(db) {
  const today = new Date(now).toISOString().slice(0, 10);
  saveSettings(db, {
    ...NO_CLAUDE, 'rss.enabled': '0', 'release_watch.config': JSON.stringify({ defaultsVersion: 1, enabled: false, refreshHour: 6, versionsPerSource: 5, sources: RELEASES }), 'release_watch.latest_digest': JSON.stringify({ date: today, generatedAt: ago(5), sources: RELEASES.slice(0, 2).map(releaseOf) }),
    'shopping.config': JSON.stringify({ defaultsVersion: 2, enabled: false, refreshHour: 7, maxItemsPerSource: 6, sources: SHOPS }),
    'shopping.latest_digest': JSON.stringify({ date: today, generatedAt: ago(3), items: [offer(SHOPS[0], '無洗米 5kg', 2480, 0, '本日限り'), offer(SHOPS[1], 'コーヒー豆 500g', 1280, 330, '20%OFF'), offer(SHOPS[2], 'メモリ 32GB', 9800, null)], failures: [{ sourceName: '見本の通販', message: 'HTTP 503' }] }),
  });
  insert(db, 'recommendation_runs', [{ started_at: '2026-12-20 00:00:00', finished_at: '2026-12-20 00:12:00', status: 'done', result_count: 3, duration_ms: 720_000, results_json: JSON.stringify([
    { title: 'Vulkan の同期を図で追う', url: 'https://docs.example.test/sync', why: '今週は描画の待ちで 3 日止まっている。バリアの範囲を図で見直すと、原因を絞れる。', expected_value: '待ちの多い所を 1 つ減らす手がかり', axis: 'stagnation', agent_kinds: ['git_commits', 'claude_prompts'] },
    { title: '新しい圧縮形式の比べ', url: 'https://blog.example.test/compress', why: 'ブックマークに古い記事しか無い分野の、最近の動き。', expected_value: '次に試す形式を選べる', axis: 'news_antenna', agent_kinds: ['news', 'bookmarks'] },
    { title: 'もう保存した記事', url: 'https://saved.example.test/', why: '前に保存したものと同じ話の続き。', axis: null, agent_kinds: ['notes_digs'] },
  ]) }]);
  insert(db, 'bookmarks', [{ url: 'https://saved.example.test/', title: 'もう保存した記事', html_path: '', status: 'done' }]);
  const tags = [tag('言語', 'C++'), tag('プロジェクト', '見本'), tag('内容タイプ', '設計'), tag('技術領域', 'グラフィックス')];
  const refs = JSON.stringify([{ kind: 'git_commit', ref: 'abc1234', repo: '見本' }, { kind: 'claude_code_prompt', ref: '0f3e', repo: '見本' }]);
  insert(db, 'ai_articles', Array.from({ length: 8 }, (_, index) => ({ title: `描画の待ちを減らす話 その ${index + 1}`, body_md: '# 何が起きていたか\n\nバリアの範囲が広く、**使わない段まで待っていた**。\n\n## 直し方\n\n- 段を絞る\n- 1 回にまとめる\n\n```cpp\nbarrier(kTransfer, kShaderRead);\n```\n\n| 前 | 後 |\n|---|---|\n| 4.1 ms | 2.3 ms |', origin: index % 3 ? 'digest' : 'requested', for_date: today, tags: JSON.stringify(tags.slice(index % 3)), source_refs: refs, note_id: index === 1 ? 'n' : null, created_at: ago(index * 5) })));
  insert(db, 'ai_article_seeds', [['全文検索を日本語で使う', '3 文字の索引で、日本語の部分一致を速くした話。', '失敗した形から書く'], ['小さな UI の作り方', 'JS をほとんど書かずに、部分だけを差し替える。', null]].map(([title, summary, angle], index) => ({ title, summary, angle, source_refs: refs, for_date: today, status: 'pending', created_at: ago(index + 1) })));
  insert(db, 'ai_advice', [{ for_date: today, body_md: '## 今週のおすすめ\n\n1. **待ちの原因を 1 つに絞る**。同じ所を 3 日見ている。\n2. 夜の作業を 1 時間早く切り上げる。\n\n> 迷ったら、小さく測ってから直す。', created_at: ago(4) }]);
  insert(db, 'rss_feeds', [{ id: 1, url: 'https://news.example.test/feed', title: '見本の新聞', category: '技術', last_status: 'ok', last_fetched_at: '2026-12-20 00:00:00' }, { id: 2, url: 'https://trends.example.test/', kind: 'google_trends', title: '急上昇の言葉', category: 'トレンド', last_status: 'error', last_error: 'HTTP 503', last_fetched_at: '2026-12-20 00:00:00' }, { id: 3, url: 'https://b.example.test/', kind: 'hatena', title: '見本のブックマーク', enabled: 0 }]);
  const article = { feed_id: 1, url: 'https://news.example.test/1', fetched_at: ago(1) };
  insert(db, 'rss_articles', [
    { ...article, guid: '1', title: '描画の新しい仕組みが公開された', summary: '見本の団体が、待ちを減らす新しい仕組みを公開した。いくつかの機種で先に使える。', published_at: ago(2), ai_score: 0.92, ai_reason: 'いま取り組んでいる描画の話に近い', ai_matched: 'グラフィックス', ai_status: 'done', ai_summary: '待ちの範囲を自動で決める仕組み。古い書き方のままでも動く。', starred: 1 },
    { ...article, feed_id: 2, guid: '2', title: '見本の言葉', meta_json: JSON.stringify({ approx_traffic: '20000+', news: [{ title: '見本の言葉が話題に', url: 'https://news.example.test/2', source: '見本の新聞' }] }), published_at: ago(4), ai_score: 0.48, ai_status: 'done', read_at: ago(1) },
    { ...article, guid: '3', title: '採点を待っている記事', summary: '短い概要。', published_at: ago(6), ai_status: 'pending' },
  ]);
  insert(db, 'rss_interests', [{ label: 'グラフィックス', prompt: '描画の仕組み・新しい API・速くする工夫。製品の宣伝は要らない。', weight: 1.5 }, { label: 'ゲームの作り方', prompt: '小さなチームの作り方の話。', enabled: 0 }]);
  insert(db, 'rss_digests', [{ date: today, content: '# 今日のまとめ\n\n- **描画の新しい仕組み**が公開された ([記事](https://news.example.test/1))\n- 見本の言葉が急に増えた\n\n## 気になる動き\n\n待ちを減らす話が 3 本続いている。', created_at: ago(1) }]);
}

const ai = (sub) => ['.tab[data-tab="ai"]', `[data-ai-sub="${sub}"]`];
const rss = (sub) => ['.tab[data-tab="rss"]', `[data-sub="${sub}"]`];
export const pages = [
  { name: 'recommend', path: '/ui/ai/recommend', clicks: ai('recommend') }, { name: 'articles', path: '/ui/ai/articles', clicks: ai('articles') }, { name: 'article', path: '/ui/ai/articles?open=1', clicks: [...ai('articles'), '[data-article-toggle="1"]'] }, { name: 'seeds', path: '/ui/ai/seeds', clicks: ai('seeds') },
  { name: 'advice', path: '/ui/ai/advice', clicks: ai('advice') }, { name: 'releases', path: '/ui/ai/releases', clicks: ai('releases') }, { name: 'release-settings', path: '/ui/ai/releases/settings?source=engine', clicks: [...ai('releases'), '.rw-settings summary'] }, { name: 'trending', path: '/ui/ai/trends', clicks: ai('trends') },
  { name: 'digest', path: '/ui/rss', clicks: rss('digest') }, { name: 'discover', path: '/ui/rss/discover', clicks: rss('discover') }, { name: 'feeds', path: '/ui/rss/feeds', clicks: rss('feeds') }, { name: 'interests', path: '/ui/rss/interests', clicks: rss('interests') }, { name: 'rss-settings', path: '/ui/rss/settings', clicks: rss('settings') },
  { name: 'shopping', path: '/ui/shopping', clicks: ['.tab[data-tab="shopping"]'] }, { name: 'shop-settings', path: '/ui/shopping/settings?source=online', clicks: ['.tab[data-tab="shopping"]', '.shopping-settings summary'] },
];
