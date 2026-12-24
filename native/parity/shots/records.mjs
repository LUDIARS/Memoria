// 見比べる画像の材料: データベース > 辞書・ドメイン、クレバーサーチ。中身は全部、作り物
const TERMS = [
  ['FTS5', 'SQLite に入っている全文検索の仕組み。\n日本語は trigram で索引を作ると、3 文字以上の部分一致で探せる。', '2 文字の語は LIKE に頼る'], ['staging buffer', 'CPU と GPU の間でデータを受け渡すための、一時的な置き場。', ''], ['RAII', '資源の確保と解放を、オブジェクトの寿命に結びつける書き方。', 'Vulkan のハンドルにも使う'],
  ['workgroup', 'compute shader で、1 回にまとめて動く単位。', ''], ['WAL', '書き込みを先に別のファイルへ足していく、データベースの記録の方式。', ''], ['セッションの束ね', '', 'あとで調べる'],
];
const DOMAINS = [
  ['docs.example.test', '見本ドキュメント', 'グラフィックス API の仕様と手引きを公開しているサイト。', '- 仕様を読む\n- 見本のコードを試す', 'ドキュメント', 12], ['blog.example.test', '見本の技術ブログ', 'ゲームエンジンの作り方を扱う個人のブログ。', '- 記事を読む', 'ブログ', 5],
  ['shop.example.test', '見本の店', 'PC の部品を売る通販サイト。', '- 部品を買う', '通販', 2],
];

export function seed(db) {
  const entry = db.prepare("INSERT INTO dictionary_entries (id, term, definition, notes, created_at, updated_at) VALUES (?, ?, ?, ?, '2026-12-01 00:00:00', ?)");
  TERMS.forEach(([term, definition, notes], index) => entry.run(index + 1, term, definition, notes, `2026-12-2${index % 4} 03:00:00`));
  db.exec("INSERT INTO dig_sessions (id, query, theme, status, result_json, created_at) VALUES (1, 'SQLite の全文検索', 'SQLite', 'done', '{\"summary\":\"trigram を使う\",\"sources\":[]}', '2026-12-20 00:00:00')");
  db.exec("INSERT INTO bookmarks (id, url, title, html_path, summary, status, created_at, updated_at) VALUES (1, 'https://docs.example.test/fts5', '全文検索の手引き', '', 'SQLite の全文検索を、日本語で使うための手引き。', 'done', '2026-12-20 00:00:00', '2026-12-20 00:00:00')");
  db.exec("INSERT INTO dictionary_links (entry_id, source_kind, source_id) VALUES (1, 'dig', 1), (1, 'bookmark', 1), (1, 'cloud', 99)");
  db.exec("INSERT INTO user_stopwords (word, lower) VALUES ('ブラウザ', 'ブラウザ'), ('広告', '広告')");
  const domain = db.prepare("INSERT INTO domain_catalog (domain, title, site_name, description, can_do, kind, user_edited, domain_private, status, fetched_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, 'done', '2026-12-20 00:00:00')");
  const visit = db.prepare("INSERT INTO page_visits (url, title, first_seen_at, last_seen_at, visit_count) VALUES (?, '', '2026-12-01 00:00:00', datetime('now'), ?)");
  DOMAINS.forEach(([name, site, description, canDo, kind, visits], index) => { domain.run(name, site, site, description, canDo, kind, index === 0 ? 1 : 0, index === 2 ? 1 : 0); visit.run(`https://${name}/`, visits); });
  db.exec("INSERT INTO domain_catalog (domain, status) VALUES ('new.example.test', 'pending'); INSERT INTO domain_catalog (domain, status, error) VALUES ('old.example.test', 'error', 'fetch: 404')");
  const activity = db.prepare("INSERT INTO activity_events (kind, occurred_at, source, ref_id, content) VALUES ('git_commit', ?, 'sample', ?, ?)");
  for (let index = 0; index < 24; index += 1) activity.run(`2026-${String(7 + index % 6).padStart(2, '0')}-1${index % 10} 03:00:00`, `r${index}`, `検索の索引を直す (${index + 1})。日本語の語の切り方と、並び順をそろえた`);
}

/** クレバーサーチは、探すとレポートができる */
export const pages = [
  { name: 'dictionary', path: '/ui/database/dict', clicks: ['.tab[data-tab="database"]', '#databaseSubtabs [data-db-sub="dict"]'] },
  { name: 'dictionary-entry', path: '/ui/database/dict?open=1', clicks: ['.tab[data-tab="database"]', '#databaseSubtabs [data-db-sub="dict"]', '.dict-item[data-id="1"]'] },
  { name: 'domain', path: '/ui/database/domain', clicks: ['.tab[data-tab="database"]', '#databaseSubtabs [data-db-sub="domain"]'] },
  { name: 'domain-entry', path: '/ui/database/domain?open=docs.example.test', clicks: ['.tab[data-tab="database"]', '#databaseSubtabs [data-db-sub="domain"]', '.dict-item[data-domain="docs.example.test"]'] },
  { name: 'clever-search', path: '/ui/clever-search', clicks: ['.tab[data-tab="clever-search"]'] },
];
