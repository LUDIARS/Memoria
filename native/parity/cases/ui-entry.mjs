// 画面の入り口: / と、前の画面の番地 (/?tab=…。知らせの url・共有の戻り先) が、新しい画面の当たる所を開くこと
import { NO_CLAUDE, saveSettings } from '../lib/fake-llm-api.mjs';
import { open } from '../lib/screens.mjs';

const BOOKMARKS = '<title>📚 ブックマーク — Memoria</title>';

export function seed(db) {
  saveSettings(db, NO_CLAUDE);
  db.exec(`INSERT INTO bookmarks (id, url, title, html_path, status, created_at, updated_at) VALUES (1, 'https://a.test/', 'しおり 1', '', 'done', '2025-01-01 00:00:00', '2025-01-01 00:00:00');
    INSERT INTO dig_sessions (id, query, status, result_json, created_at) VALUES (7, '描画 <b>', 'done', '{"sources":[]}', '2025-01-01 00:00:00');
    INSERT INTO diary_entries (date, notes, status) VALUES ('2025-01-02', '覚え書き', 'done')`);
}

/** 前の画面のファイルは、もう配らない */
const GONE = ['/style.css', '/app.js', '/src/app.ts'];

export const requests = [
  ...['/', '/index.html', '/ui', '/ui/', '/?tab=bookmarks', '/?tab=none', '/?source=pwa'].map((path) => open(path, { shows: [BOOKMARKS, 'しおり 1'] })),
  open('/?tab=dig&dig=7', { shows: ['描画 &lt;b&gt;'] }),
  open('/?tab=dig&dig=99', { status: 200 }),
  open('/?tab=diary&date=2025-01-02', { shows: ['覚え書き'] }),
  open('/?tab=weather', { shows: ['<title>🌤 天気 — Memoria</title>'] }),
  open('/?tab=rss', { shows: ['記事がありません'] }),
  open('/?tab=worklog', { shows: ['<title>⚠ エラー — Memoria</title>'] }),
  open('/?share=ok&u=https%3A%2F%2Fa.test%2F%3Cb%3E', { shows: [BOOKMARKS, '📌 「https://a.test/&lt;b&gt;」を受け付けました'] }),
  open('/?share=invalid', { shows: ['⚠ 共有された URL を解釈できませんでした'] }),
  open('/share?text=%E6%96%87%E3%81%A0%E3%81%91', { shows: [BOOKMARKS, '⚠ 共有された URL を解釈できませんでした'] }),
  open('/ui/database', { shows: [BOOKMARKS] }),
  open('/ui/none', { status: 404, shows: ['この番地の画面はありません。'] }),
  ...GONE.map((path) => open(path, { status: 404 })),
];

/** API を呼ぶ要求が無いので、失敗の記録は全部、画面を開いたときのもの */
export const fixRow = (table, row) => (table === 'app_http_errors' ? null : row);
