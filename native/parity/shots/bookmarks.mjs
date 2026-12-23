// 見比べる画像の材料: データベース > ブックマーク・設定 > 通知。中身は全部、作り物
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

const TOPICS = [
  ['Vulkan のメモリ割り当てを読み解く', 'graphics'], ['C++23 の std::expected を実務で使う', 'C++'], ['SQLite の WAL とチェックポイント', 'データベース'], ['日本語の全文検索を FTS5 で', '検索'],
  ['ゲームエンジンのジョブシステム設計', 'ゲーム開発'], ['小さな HTTP サーバを書いて学ぶ', 'ネットワーク'], ['WebGPU のシェーダ入門', 'graphics'], ['静的解析で落とし穴を見つける', 'ツール'],
];
const WORDS = ['Vulkan', 'メモリ', '割り当て', 'ヒープ', 'VMA', 'バッファ', 'イメージ', '断片化', 'アラインメント', 'ステージング', 'GPU', '同期'];

export function seed(db, dir) {
  mkdirSync(join(dir, 'html'), { recursive: true });
  writeFileSync(join(dir, 'html', 'sample.html'), '<title>見本</title><p>本文</p>');
  const bookmark = db.prepare("INSERT INTO bookmarks (id, url, title, html_path, summary, memo, status, error, created_at, updated_at, last_accessed_at, access_count) VALUES (?, ?, ?, 'sample.html', ?, ?, ?, ?, ?, '2026-12-01 00:00:00', ?, ?)");
  const category = db.prepare('INSERT INTO bookmark_categories (bookmark_id, category) VALUES (?, ?)');
  for (let index = 0; index < 70; index += 1) {
    const [title, name] = TOPICS[index % TOPICS.length];
    const failed = index === 2;
    bookmark.run(index + 1, `https://example.test/articles/${2026 - index % 3}/${index + 1}`, index < TOPICS.length ? title : `${title} (${index})`,
      failed ? null : `${title}についての解説。基本の考え方から、手を動かして確かめる手順、よくある失敗とその直し方までを順に説明している。`, index === 0 ? 'エンジンの割り当て直しのときに読み返す。\n図 3 が分かりやすい。' : '',
      failed ? 'error' : 'done', failed ? 'claude exited with 1' : null, `2026-12-${String(20 - index % 19).padStart(2, '0')} 03:0${index % 10}:00`, index % 2 ? null : '2026-12-22 10:00:00', index % 5);
    category.run(index + 1, name);
    if (index % 3 === 0) category.run(index + 1, 'あとで読む');
  }
  db.prepare("INSERT INTO word_clouds (origin, origin_bookmark_id, label, status, result_json) VALUES ('bookmark', 1, '見本', 'done', ?)")
    .run(JSON.stringify({ words: WORDS.map((word, index) => ({ word, weight: 100 - index * 8, sources: 1, kept: true, reason: '' })) }));
  db.exec("INSERT INTO accesses (bookmark_id, accessed_at) VALUES (1, '2026-12-20 03:00:00'), (1, '2026-12-22 10:00:00')");
  db.exec("INSERT INTO push_subscriptions (endpoint, p256dh, auth, user_agent) VALUES ('https://push.test/1', 'k', 'a', '見本の端末')");
}

// name: 画像の名前、path: 新しい画面の番地、clicks: 前の画面 (/) で順に押すところ
export const pages = [
  { name: 'bookmarks', path: '/ui/database/bookmarks', clicks: ['.tab[data-tab="database"]'] },
  { name: 'bookmark-detail', path: '/ui/database/bookmarks?open=1', clicks: ['.tab[data-tab="database"]', '.card[data-id="1"]'] },
  { name: 'notices', path: '/ui/settings/notices', clicks: ['#aiSettingsBtn', '.settings-tab[data-stab="privacy"]'] },
];
