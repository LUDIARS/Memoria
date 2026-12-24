// 画面: データベース > 辞書・ドメイン、クレバーサーチ、キュー。同じ操作を Node 版は API へ、C++ 版はフォームで送り、終わりの DB が同じことを確かめる
import { actioTask, startActioPair } from '../lib/fake-actio.mjs';
import { NO_CLAUDE, saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';
import { fixRow as fixScreenRow } from '../lib/screens.mjs';
import { allJobsDone } from '../lib/waiting.mjs';

const shim = new URL('../fixtures/search-shim.mjs', import.meta.url).href;
const NO_SEARCH = 'http://198.51.100.7:1';		// 本物の検索エンジンへ聞きに行かせない

const DICT = '/ui/database/dict';
const DOMAIN = '/ui/database/domain';
const SEARCH = '/ui/clever-search';
const MANY = 130;		// 1 回に出す引用の数 (100) より多く

const result = (words) => JSON.stringify({ summary: 's', words });
const seedWith = (llm) => (db) => {
  saveSettings(db, NO_CLAUDE);
  for (const task of ['domain_classify', 'dig', 'dig_preview']) db.prepare("INSERT INTO app_settings (key, value) VALUES (?, 'gamma')").run(`llm.${task}.provider`);
  db.prepare("INSERT INTO app_settings (key, value) VALUES ('llm.gamma.base_url', ?)").run(`${llm.base}/scripted/v1`);
  const entry = db.prepare("INSERT INTO dictionary_entries (id, term, definition, notes, created_at, updated_at) VALUES (?, ?, ?, ?, '2025-01-01 00:00:00', ?)");
  entry.run(1, '用語 <b>', '説明 & "引用"\n2 行目', 'メモ</textarea><b>', '2025-03-01 00:00:00');
  entry.run(2, '説明の無い語', null, 'メモだけ', '2025-02-01 00:00:00');
  entry.run(3, '消す語', '', null, '2025-01-05 00:00:00');
  for (let index = 0; index < 70; index += 1) entry.run(100 + index, `語 ${index}`, 'とても長い説明'.repeat(60), null, `2024-01-01 00:${String(index % 60).padStart(2, '0')}:00`);
  db.exec("INSERT INTO bookmarks (id, url, title, html_path, status, created_at, updated_at) VALUES (1, 'https://b.test/1?a=1&b=2', '元の <記事>', '', 'done', '2025-01-01 00:00:00', '2025-01-01 00:00:00'), (2, 'javascript:alert(1)', '悪い URL', '', 'done', '2025-01-01 00:00:00', '2025-01-01 00:00:00')");
  db.exec("INSERT INTO dig_sessions (id, query, status, created_at) VALUES (1, '元のディグ', 'error', '2025-01-01 00:00:00')");
  db.prepare("INSERT INTO word_clouds (id, origin, label, status, result_json, created_at) VALUES (1, 'dig', '元の雲', 'done', ?, '2025-01-01 00:00:00')").run(result([]));
  const link = db.prepare('INSERT INTO dictionary_links (entry_id, source_kind, source_id, added_at) VALUES (1, ?, ?, ?)');
  [['cloud', 1], ['dig', 1], ['bookmark', 1], ['bookmark', 2], ['bookmark', 99]].forEach(([kind, id], index) => link.run(kind, id, `2025-01-01 00:00:0${index}`));
  db.exec("INSERT INTO user_stopwords (word, lower) VALUES ('100%', '100%'), ('隠した <語>', '隠した <語>')");
  db.exec(`INSERT INTO domain_catalog (domain, title, site_name, description, can_do, kind, notes, user_edited, status, error, fetched_at) VALUES
    ('a.test', 'A', 'サイト <A>', ' 説明 & ', '- 読む', 'ブログ', 'メモ', 1, 'done', NULL, '2025-01-01 00:00:00'), ('b.test:8080', NULL, NULL, NULL, NULL, NULL, NULL, 0, 'error', '読めません', NULL), ('wait.invalid', NULL, NULL, NULL, NULL, NULL, NULL, 0, 'pending', NULL, NULL)`);
  db.exec(`INSERT INTO page_visits (url, title, first_seen_at, last_seen_at, visit_count) VALUES ('https://a.test/1', '', '2025-01-01 00:00:00', datetime('now'), 3), ('https://a.test/2', '', '2025-01-01 00:00:00', '2025-01-01 00:00:00', 5), ('https://new.invalid/a', '', '2025-01-01 00:00:00', '2025-01-01 00:00:00', 1)`);
  const event = db.prepare("INSERT INTO activity_events (kind, occurred_at, source, ref_id, content) VALUES ('git_commit', ?, 'Memoria', ?, ?)");
  for (let index = 0; index < MANY; index += 1) event.run(`2025-0${1 + index % 9}-10 00:00:00`, `r${index}`, `量子の記録 ${index} <i>`);
};

const open = (path, more = {}) => ({ screen: { path, ...more } });
const both = (method, path, body, screen, note) => ({ method, path, body, screen, note });

const DICTIONARY = [
  open(DICT, { shows: ['用語 &lt;b&gt;', '説明 &amp; &quot;引用&quot;', '5 件リンク', 'メモだけ', '60 / 73 件表示中', 'もっと表示 (残り 13 件)', '今後出さない語 (2)', '隠した &lt;語&gt;'], hides: ['用語 <b>'] }),
  open(`${DICT}?offset=60`, { shows: ['73 / 73 件表示中'], hides: ['もっと表示'] }), open(`${DICT}?q=${encodeURIComponent('メモだけ')}`, { shows: ['説明の無い語'], hides: ['用語'] }), open(`${DICT}?q=none`, { shows: ['当てはまる単語はありません'] }), 
  both('GET', '/api/bookmarks/99', undefined, { path: `${DICT}?open=1`, shows: ['&lt;/textarea&gt;&lt;b&gt;', '説明 &amp; &quot;引用&quot;\n2 行目</textarea>', '🌐 雲: 元の雲', '/ui/dig?cloud=1', '/ui/dig?open=1', '🔎 ディグ: 元のディグ', '📑 元の &lt;記事&gt;', 'href="https://b.test/1?a=1&amp;b=2"', 'bookmark #99 (もうありません)'], hides: ['javascript:'] }),
  both('GET', '/api/dictionary/999', undefined, { path: `${DICT}?open=999`, shows: ['class="detail" hidden'] }), both('GET', '/api/dictionary/x', undefined, { path: `${DICT}?offset=x&open=x`, shows: ['60 / 73'] }),
  both('POST', '/api/dictionary', { term: '足した語' }, { path: `${DICT}/add`, form: { term: ' 足した語 ' }, shows: ['「足した語」を追加しました', 'value="足した語"', 'まだありません'] }), both('POST', '/api/dictionary', { term: '説明の無い語' }, { path: `${DICT}/add`, form: { term: '説明の無い語' }, shows: ['もう辞書にあります', 'メモだけ</textarea>'] }),
  open(`${DICT}/add`, { form: { term: '  ' }, status: 400, shows: ['単語を書いてください'] }),
  both('PATCH', '/api/dictionary/1', { term: '用語', definition: ' 直した説明\n<b>\n', notes: '' }, { path: `${DICT}/1/save`, form: { term: ' 用語 ', definition: ' 直した説明\n<b>\n', notes: '' }, from: `${DICT}?q=x&open=2`, shows: ['保存しました', 'メモだけ</textarea>'] }),
  open(`${DICT}/1/save`, { form: { term: '', definition: 'x', notes: 'x' }, status: 400, shows: ['単語は必須です'] }), both('PATCH', '/api/dictionary/999', { term: 'x', definition: '', notes: '' }, { path: `${DICT}/999/save`, form: { term: 'x', definition: '', notes: '' }, status: 404 }),
  { screen: { path: `${DICT}/1/unlink`, form: { confirm: 'この記録とのつながりを外しますか？', kind: 'dig', source: '1' }, shows: ['つながりを外しますか？', 'name="kind" value="dig"'] }, note: '確かめるまで外さない' },
  both('DELETE', '/api/dictionary/1/links?source_kind=bookmark&source_id=99', undefined, { path: `${DICT}/1/unlink`, form: { kind: 'bookmark', source: '99' }, shows: ['つながりを外しました', '元の雲'], hides: ['#99'] }), both('DELETE', '/api/dictionary/1/links?source_kind=x&source_id=1', undefined, { path: `${DICT}/1/unlink`, form: { kind: 'x', source: '1' }, status: 400 }),
  { screen: { path: `${DICT}/3/delete`, form: { confirm: '「消す語」を辞書から削除しますか？' }, shows: ['はい'] }, note: '確かめるまで消さない' },
  both('DELETE', '/api/dictionary/3', undefined, { path: `${DICT}/3/delete`, form: { x: '1' }, from: `${DICT}?q=${encodeURIComponent('消す')}`, shows: ['削除しました', '当てはまる単語はありません'] }),
  both('DELETE', `/api/stopwords/${encodeURIComponent(encodeURIComponent('100%'))}`, undefined, { path: `${DICT}/unhide`, form: { word: '100%' }, shows: ['「100%」を、また出すようにしました', '今後出さない語 (1)'] }),
];

const DOMAINS = [
  open(DOMAIN, { shows: ['サイト &lt;A&gt;', '説明 &amp;\n\nできること:\n- 読む', '本日 3 / 週 3', '分類失敗', '分類中', 'data-refresh="4"', 'アクセス記録に出てきたドメイン'] }), open(`${DOMAIN}?q=a.te`, { shows: ['サイト'], hides: ['b.test'] }), open(`${DOMAIN}?q=none`, { shows: ['当てはまるドメインはありません'] }),
  open(`${DOMAIN}?open=a.test`, { shows: ['<b>8</b><span>累計', '<b>✓</b>', '<b>済み</b>', 'https://a.test/', ' 説明 &amp; </textarea>', '日記のドメイン欄に出しています'] }), open(`${DOMAIN}?q=none&open=b.test%3A8080`, { shows: ['読めません', '<b>0</b><span>本日', '/ui/database/domain/b.test%3A8080/save'] }),
  both('GET', '/api/domains/none.test', undefined, { path: `${DOMAIN}?open=none.test`, shows: ['class="detail" hidden'] }),
  both('PATCH', '/api/domains/a.test', { site_name: ' 新しい名前 ', description: '', can_do: '- 読む\n- 書く', kind: 'x', notes: '' }, { path: `${DOMAIN}/a.test/save`, form: { site_name: ' 新しい名前 ', description: '', can_do: '- 読む\n- 書く', kind: 'x', notes: '' }, shows: ['保存しました', 'value=" 新しい名前 "'] }),
  both('PATCH', '/api/domains/none.test', { site_name: '', description: '', can_do: '', kind: '', notes: '' }, { path: `${DOMAIN}/none.test/save`, form: { site_name: '', description: '', can_do: '', kind: '', notes: '' }, status: 404 }),
  both('PATCH', '/api/domains/b.test:8080', { domain_private: true }, { path: `${DOMAIN}/b.test%3A8080/private`, form: { private: '1' }, shows: ['日記では出さないようにしました', '日記のドメイン欄には出していません', 'value="0"'] }), both('PATCH', '/api/domains/a.test', { domain_private: false }, { path: `${DOMAIN}/a.test/private`, form: { private: '0' }, shows: ['日記に出すようにしました'] }),
  both('POST', '/api/domains/from-url', { url: 'https://Added.invalid/x' }, { path: `${DOMAIN}/add`, form: { url: ' https://Added.invalid/x ' }, shows: ['追加しました: added.invalid'] }), both('POST', '/api/domains/from-url', { url: 'b.test:8080' }, { path: `${DOMAIN}/add`, form: { url: 'b.test:8080' }, shows: ['もうあるので、分類し直します'] }), both('POST', '/api/domains/from-url', { url: 'localhost' }, { path: `${DOMAIN}/add`, form: { url: 'localhost' }, status: 400 }), both('POST', '/api/domains/from-url', { url: '' }, { path: `${DOMAIN}/add`, form: { url: '' }, status: 400 }), allJobsDone,
  { screen: { path: `${DOMAIN}/classify-visited`, form: { confirm: '実行しますか？' }, shows: ['はい'] }, note: '確かめるまで始めない' },
  both('POST', '/api/domains/recatalog-all', { force: false }, { path: `${DOMAIN}/classify-visited`, form: { x: '1' }, shows: ['1 件を分類に回しました (アクセスのあった 2 ドメインのうち、1 件はもう辞書にあります)'] }), allJobsDone,
  both('POST', '/api/domains/a.test/regenerate', undefined, { path: `${DOMAIN}/a.test/classify`, form: { x: '1' }, shows: ['分類をやり直します'] }), both('POST', '/api/domains/localhost/regenerate', undefined, { path: `${DOMAIN}/localhost/classify`, form: { x: '1' }, status: 400 }), allJobsDone,
  both('DELETE', '/api/domains/wait.invalid', undefined, { path: `${DOMAIN}/wait.invalid/delete`, form: { x: '1' }, from: `${DOMAIN}?open=wait.invalid`, shows: ['削除しました', 'class="detail" hidden'], hides: ['id="domain-wait.invalid"'] }),
];

const SEARCHES = [
  open(SEARCH, { shows: ['まだありません', 'レポート作成'] }), open(`${SEARCH}/search`, { form: { query: ' ' }, status: 400, shows: ['検索語を入力してください'] }),
  both('POST', '/api/clever-search', { query: '量子', refresh: false }, { path: `${SEARCH}/search`, form: { query: ' 量子 ' }, shows: ['「量子」', 'レポートを作りました (', '開発・活動ログ', '130 件</span>', '全引用 130 件を展開', '量子のタスク &lt;b&gt;', '&lt;i&gt;', '2025-01', 'side-list'], hides: ['id="citations-development"'] }),
  both('POST', '/api/clever-search', { query: '量子', refresh: false }, { path: `${SEARCH}/search`, form: { query: '量子' }, shows: ['保存済みのものを表示しました'] }), both('POST', '/api/clever-search', { query: '量子', refresh: true }, { path: `${SEARCH}/search`, form: { query: '量子', refresh: '1' }, shows: ['レポートを作りました'] }),
  open(`${SEARCH}?report=1&all=development`, { shows: ['id="citations-development"', '100 / 130 件表示中', 'offset=100', 'たたむ'] }), open(`${SEARCH}?report=1&all=development&offset=100`, { shows: ['130 / 130 件表示中'], hides: ['もっと表示'] }),
  both('POST', '/api/clever-search', { query: '元の', refresh: false }, { path: `${SEARCH}/search`, form: { query: '元の' }, shows: ['ブックマーク #1', '/ui/database/bookmarks?open=1', '/ui/dig?open=1', '元の &lt;記事&gt;</a>'] }),
  both('POST', '/api/clever-search', { query: '無い言葉', refresh: false }, { path: `${SEARCH}/search`, form: { query: '無い言葉' }, shows: ['一致する記録はありませんでした'] }), both('POST', '/api/clever-search', { query: 'x'.repeat(121), refresh: false }, { path: `${SEARCH}/search`, form: { query: 'x'.repeat(121) }, status: 400 }),
  both('GET', '/api/clever-search/reports/999', undefined, { path: `${SEARCH}?report=999`, shows: ['このレポートはもうありません'] }),
];

const JOBS = [
  open('/ui/queue', { shows: ['いま動いている作業はありません', '🏷 ドメイン分類', '✓ 済み', 'added.invalid', 'data-refresh="5"'] }),
  both('POST', '/api/dig', { query: '印の無い問い', search_engine: 'default' }, { path: '/ui/dig/start', form: { query: '印の無い問い' } }), allJobsDone, open('/ui/queue', { shows: ['🔎 ディグ', '✗ 失敗', '[dig] [印の無い問い] 印の無い問い', 'class="failure"'] }),
];

export async function setup() {
  const llm = await startFakeApi();
  const actio = await startActioPair({ tasks: [actioTask('t1', { title: '量子のタスク <b>', updatedAt: '2026-01-02T00:00:00.000Z' })] });
  return { ...actio, env: { ...actio.env, MEMORIA_DUCKDUCKGO_BASE: NO_SEARCH, MEMORIA_BING_BASE: NO_SEARCH, NODE_OPTIONS: `--import ${shim}` }, requests: [open('/ui/queue', { shows: ['履歴はまだありません'] }), ...DICTIONARY, ...SEARCHES, ...DOMAINS, ...JOBS], seed: seedWith(llm), check: () => [...llm.unpaired(), ...actio.check()], stop: async () => { llm.close(); await actio.stop(); } };
}

/** 報告の代表の引用は乱数で選び、時間は毎回違う。つながらない相手の理由は、部品で文が違う */
export function fixRow(table, row) {
  if (table === 'clever_search_reports') {
    const report = JSON.parse(row.report_json);
    const categories = report.categories.map((category) => ({ ...category, representatives: category.count > 5 ? category.representatives.length : category.representatives }));
    return { ...row, search_elapsed_ms: 0, report_json: { ...report, categories, searchElapsedMs: 0 } };
  }
  if (table === 'domain_catalog' && row.error?.startsWith('fetch: ')) return { ...row, error: 'fetch: <理由>' };
  return fixScreenRow(table, table === 'clever_search_sources' ? { ...row, id: 0 } : row);
}
