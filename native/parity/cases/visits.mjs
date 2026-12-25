// 閲覧の記録: 拡張からの知らせ・未保存の訪問・ブックマークし忘れの候補・作業ログのブラウジング
import { notSummarized } from '../lib/compare.mjs';
import { daysAgo, inUtc, makeRandom, sqlTime } from '../lib/samples.mjs';

// ドメインの分類とページ情報の取得は C2 で比べる
export const env = { MEMORIA_BOOKMARK_TOKEN: 'parity-bookmark-token' };

const HOSTS = ['a.test', 'B.test', 'docs.example.com', 'localhost', '127.0.0.1:8080', '[::1]:81', '日本語.jp', 'c.test:8443'];
const PATHS = ['', '/', '/docs', '/docs/a?q=1#x', '/Docs/b', '//double', '/%E3%81%82/x', '/x y'];
const ODD_URLS = ['chrome://settings/privacy', 'app://Host.Name:9/docs/x', 'about:blank', 'mailto:a@b.test', 'not a url', 'http://', 'file:///C:/docs/x', 'https://user:pw@a.test/docs/z'];

// 自動で要約しない設定なら、C++ 版は行を済みにする (Node 版は、待っているまま残る)
export const fixRow = (table, row) => (table === 'bookmarks' && row.status === 'pending' ? { ...row, status: 'done' } : row);

export function seed(db) {
  const random = makeRandom(20261224);
  db.exec(`INSERT INTO app_settings (key, value) VALUES ('features.domain_catalog.auto_classify', '0'), ('features.page_metadata.auto_fetch', '0'), ('features.bookmarks.auto_summarize', '0')`);
  const visit = db.prepare('INSERT OR IGNORE INTO page_visits (url, title, first_seen_at, last_seen_at, visit_count) VALUES (?, ?, ?, ?, ?)');
  const bookmark = db.prepare("INSERT INTO bookmarks (url, title, html_path, summary, status, created_at, updated_at) VALUES (?, ?, 'x.html', ?, 'done', ?, ?)");
  const urls = [...ODD_URLS];
  for (let i = 0; i < 700; i++) urls.push(`http${i % 3 ? 's' : ''}://${random.pick(HOSTS)}${random.pick(PATHS)}${i % 5 ? `${i}` : ''}`);
  urls.forEach((url, i) => {
    // 同じ秒に何枚も開いたタブ (点も時刻も同じ行) をたくさん作る
    const at = i < 40 ? Date.now() - 600_000 : daysAgo(Math.floor(random.next() * 80) / 2 + (i % 7) / 50);
    visit.run(url, random.pick(['題名', '', null, 'title & more']), sqlTime(at - 3_600_000), sqlTime(at), random.pick([0, 1, 1, 1, 3, 19, 20, 21, 500]));
    if (i % 9 === 0) {
      const time = sqlTime(at);
      bookmark.run(url, `保存 ${i}`, i % 2 ? '要約' : null, time, time);
      if (i % 90 === 0) bookmark.run(url, `二つ目 ${i}`, null, time, time);
    }
  });
  db.exec(`
    INSERT INTO domain_catalog (domain, title, site_name, description, can_do, kind, status) VALUES
      ('a.test', 'A', 'Aの名前', '説明', '- 読む', 'ブログ', 'done'), ('b.test', NULL, NULL, NULL, NULL, NULL, 'pending'), ('settings', 't', 's', 'd', 'c', 'k', 'done');
    INSERT INTO page_metadata (url, title, meta_description, og_description, summary, kind, status) VALUES
      ('${ODD_URLS[0]}', '設定', 'm', 'o', 's', 'k', 'done'), ('https://user:pw@a.test/docs/z', NULL, NULL, NULL, NULL, NULL, 'error');
  `);
}

// extension/background.js が送る形
const EXTENSION = { 'content-type': 'application/json', origin: 'chrome-extension://abcdefghijklmnopabcdefghijklmnop', 'sec-fetch-site': 'none', 'sec-fetch-mode': 'cors' };
const access = (body, extra = {}) => ({ method: 'POST', path: '/api/access', body: typeof body === 'string' ? body : JSON.stringify(body), headers: EXTENSION, ...extra });
const json = (method, path, body, extra = {}) => ({ method, path, body, ...extra });
const localDate = (tz, daysBack) => new Date(Date.now() - daysBack * 86_400_000).toLocaleDateString('sv-SE', { timeZone: tz });

const requestsIn = (tz) => [
  { path: '/api/extension/status', note: 'まだ何も来ていない' },
  access({ url: 'https://new.test/page?x=1', title: '新しいページ' }),
  access({ url: 'https://new.test/page?x=1', title: '' }, { note: '空の題名は前のものを残す' }),
  access({ url: 'https://new.test/page?x=1', title: null }),
  access({ url: 'https://new.test/page?x=1', title: '直した題名 😀' }),
  access({ url: 'https://日本語.jp/道', title: 5 }),
  access({ url: 'https://', title: 'x' }, { note: '解釈できない URL も記録する' }),
  access({ url: ODD_URLS[0], title: '対象外' }),
  access({ url: 'HTTPS://upper.test/' }),
  access({ url: 'chrome-extension://x' }),
  access({ url: 5 }), access({}), access('null'), access('[]'), access('壊れた本文'), access(''),
  access({ url: 'https://saved.test/', title: '保存済み' }),
  json('POST', '/api/bookmark', { url: 'https://saved.test/', title: '保存済み', html: '<p>x</p>' }, { headers: { host: 'localhost' }, intended: notSummarized }),
  access({ url: 'https://saved.test/', title: '保存済み' }, { note: 'ブックマークの回数も増える' }),
  { path: '/api/extension/status', mask: ['age_ms'] },
  { path: '/api/visits/unsaved' },
  { path: '/api/visits/unsaved?since=2000-01-01' },
  { path: `/api/visits/unsaved?since=${encodeURIComponent(sqlTime(daysAgo(2.3)))}` },
  { path: '/api/visits/unsaved?since=' },
  { path: '/api/visits/unsaved/count' },
  ...['', '?days=1', '?days=7.5', '?days=90', '?days=0', '?days=-3', '?days=abc', '?days=1e3', '?days=0.0000001', '?days=15000'].map((query) => ({ path: `/api/visits/suggested${query}` })),
  ...[0, 1, 2, 3, 10].map((back) => ({ path: `/api/worklog/browsing?date=${localDate(tz, back)}` })),
  { path: `/api/worklog/browsing?date=${localDate(tz, 0)}&visit_limit=3&revisit_limit=1&domain_limit=2` },
  { path: `/api/worklog/browsing?date=${localDate(tz, 0)}&visit_limit=-3&revisit_limit=0&domain_limit=1e9` },
  { path: `/api/worklog/browsing?date=${localDate(tz, 0)}&visit_limit=2.5`, note: '小数の件数は SQLite が断る' },
  ...['', '?date=', '?date=2026-1-1', '?date=2026-01-011', '?date=2026-13-45', '?date=%EF%BC%92026-01-01'].map((query) => ({ path: `/api/worklog/browsing${query}` })),
  json('DELETE', '/api/visits', { urls: ['https://new.test/page?x=1', 5, null, 'https://none.test/', 'about:blank'] }, { intended: (json) => ({ ...json, removed: 2 }) }),
  json('DELETE', '/api/visits', { urls: [] }),
  json('DELETE', '/api/visits', { urls: 'x' }),
  json('DELETE', '/api/visits', '壊れた本文'),
  json('POST', '/api/visits/bookmark', { urls: [] }),
  json('POST', '/api/visits/bookmark', { urls: ['https://saved.test/', 'chrome://x', 5, 'https://127.0.0.1:1/', ''] }),
  json('POST', '/api/visits/bookmark', { urls: { a: 1 } }),
  json('POST', '/api/visits/bookmark', '壊れた本文'),
];
export const requests = requestsIn('Asia/Tokyo');

// 分類と取得を入れていても、この PC の中のページと、もう調べたものには何もしない
const KNOWN = {
  name: 'auto-lookup',
  seed(db) {
    const now = sqlTime(Date.now() - 300_000);
    db.exec(`
      INSERT INTO domain_catalog (domain, status) VALUES ('a.test', 'done');
      INSERT INTO page_metadata (url, status) VALUES ('https://a.test/', 'done');
      INSERT INTO page_visits (url, last_seen_at) VALUES ('https://a.test/', '${now}'), ('http://localhost:3000/', '${now}'), ('http://[::1]/', '${now}');
    `);
  },
  requests: [access({ url: 'http://localhost:3000/', title: '手元' }), access({ url: 'https://a.test/', title: 'A' }), { path: '/api/visits/unsaved' }],
};
const OLD_EVENTS = (name, time) => ({
  name,
  seed: (db) => db.prepare('INSERT INTO visit_events (url, visited_at) VALUES (?, ?)').run('https://a.test/', time),
  requests: [{ path: '/api/extension/status', mask: ['age_ms'] }],
});
export const variants = [
  inUtc({ env, seed, requests: requestsIn('UTC') }),
  KNOWN,
  OLD_EVENTS('an-hour-ago', sqlTime(Date.now() - 3_600_000)),
  OLD_EVENTS('long-ago', '2025-01-02 03:04:05'),
  OLD_EVENTS('with-zone', '2025-01-02T03:04:05Z'),
];
