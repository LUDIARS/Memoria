// 画面: ディグる (調べもの・ワードクラウド・語の窓からの下書き)。同じ操作を Node 版は API へ、C++ 版はフォームで送り、終わりの DB が同じことを確かめる
import { NO_CLAUDE, replyMark, saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';
import { fixRow as fixScreenRow } from '../lib/screens.mjs';
import { allJobsDone, maskRow } from '../lib/waiting.mjs';

const shim = new URL('../fixtures/search-shim.mjs', import.meta.url).href;
const NO_SEARCH = 'http://198.51.100.7:1';		// 検索結果のページは dig.mjs で比べている

const HOME = '/ui/dig';
const at = (query) => `${HOME}?${new URLSearchParams(query)}`;
const word = (name, weight, more = {}) => ({ word: name, weight, sources: 1, kept: true, reason: '', ...more });
const source = (index, more = {}) => ({ url: `https://found.test/${index}`, title: `記事 ${index} WebGPU の buffer`, snippet: 'staging buffer と WebGPU の話', topics: ['GPU', '同期'], ...more });
const FOUND = { summary: '**まとめ** <i>x</i>', sources: [source(1), source(2, { url: 'https://found.test/2?a=1&b=2', title: '<b>題</b>' }), source(3)], ai_overview: '下見のまとめ', results: [] };
const CLOUD = { summary: '雲の要約', words: [word('GPU', 90), word('薄い語', 5, { kept: false, reason: '別の話' }), word('<b>語</b>', 40)] };

const seedWith = (llm) => (db) => {
  saveSettings(db, NO_CLAUDE);
  for (const task of ['dig', 'dig_preview', 'cloud_extract', 'cloud_validate']) db.prepare("INSERT INTO app_settings (key, value) VALUES (?, 'gamma')").run(`llm.${task}.provider`);
  db.prepare("INSERT INTO app_settings (key, value) VALUES ('llm.gamma.base_url', ?)").run(`${llm.base}/scripted/v1`);
  const dig = db.prepare('INSERT INTO dig_sessions (id, query, theme, status, error, result_json, preview_json, raw_results_json, created_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)');
  const done = JSON.stringify({ query: 'q', summary: FOUND.summary, sources: FOUND.sources });
  const raw = JSON.stringify({ engine: 'bing', results: [{ title: '生の <結果>', url: 'https://raw.test/', snippet: '抜き書き', domain: 'raw.test' }, { title: '', url: 'javascript:alert(1)' }] });
  dig.run(1, '済んだ <調査>', 'GPU & 描画', 'done', null, done, null, null, '2025-01-01 00:00:00');
  dig.run(2, '走っている', 'GPU & 描画', 'pending', null, null, null, raw, '2025-01-02 00:00:00');
  dig.run(3, '下見まで', 'GPU & 描画', 'pending', null, null, JSON.stringify({ ai_overview: '下見の文', results: [{ title: 'p', url: 'https://p.test/' }] }), raw, '2025-01-03 00:00:00');
  dig.run(4, '失敗した', '', 'error', '読めません <x>', null, null, null, '2025-01-04 00:00:00');
  dig.run(5, 'staging のこと', '別', 'done', null, `{"summary":"雲のもと ${replyMark(CLOUD)}","sources":[{"url":"javascript:alert(1)","title":"悪い","topics":[]}]}`, null, null, '2025-01-05 00:00:00');
  dig.run(6, '始めたばかり', '別', 'pending', null, null, null, null, '2025-01-06 00:00:00');
  dig.run(7, '消す方', '消えるテーマ', 'done', null, '{"sources":[]}', null, null, '2025-01-07 00:00:00');
  const cloud = db.prepare("INSERT INTO word_clouds (id, origin, origin_dig_id, parent_cloud_id, parent_word, label, status, error, result_json, created_at) VALUES (?, 'dig', ?, ?, ?, ?, ?, ?, ?, '2025-01-01 00:00:00')");
  cloud.run(1, 1, null, null, '根の雲 <1>', 'done', null, JSON.stringify(CLOUD));
  cloud.run(2, 1, 1, 'GPU', '子の雲 A', 'done', null, JSON.stringify({ summary: '子 A', words: [word('同期', 10)] }));
  cloud.run(3, 5, 1, 'GPU', '子の雲 B', 'done', null, JSON.stringify({ summary: '子 B', words: [word('同期', 20)] }));
  cloud.run(4, 5, null, null, '作りかけ', 'pending', null, null);
  cloud.run(5, 5, null, null, '失敗の雲', 'error', '語が無い', null);
  const entry = db.prepare("INSERT INTO dictionary_entries (id, term, definition, notes, created_at, updated_at) VALUES (?, ?, ?, ?, '2025-01-01 00:00:00', '2025-01-01 00:00:00')");
  entry.run(1, '済んだ <調査>', '自分で書いた説明', null);
  entry.run(2, 'GPU', null, '自分のメモ');
  entry.run(3, '同期', null, null);
  db.exec("INSERT INTO user_stopwords (word, lower) VALUES ('隠す語', '隠す語')");
};

const open = (path, more = {}) => ({ screen: { path, ...more } });
const both = (method, path, body, screen, note) => ({ method, path, body, screen, note });

const LOOKING = [
  open(HOME, { shows: ['前のディグ (7 件)', 'GPU &amp; 描画', '済んだ &lt;調査&gt;', '<span class="count">3</span>', 'value="duckduckgo"', '調査中', '失敗', 'id="dig-result"></section>', '2025/1/1 9:00:00'], hides: ['id="dig-hint"', 'autofocus'] }),
  open(at({ theme: 'GPU & 描画' }), { shows: ['テーマ: <b>GPU &amp; 描画</b>', '前のディグ (3 件)'], hides: ['失敗した'] }), open(at({ theme: '無い' }), { shows: ['テーマ「無い」のディグはありません'] }),
  open(at({ open: 1 }), { shows: ['<b>まとめ</b> &lt;i&gt;x', '関連ワードグラフ', 'WebGPU</tspan>', 'href="https://found.test/2?a=1&amp;b=2"', '&lt;b&gt;題', 'name="urls" value="https://found.test/1" form="picked"', '前のディグ「staging のこと」につながる語', '辞書に追加', '/ui/dig/1/delete?open=1', 'data-part="popup"'], hides: ['<i>x', '<b>題'] }),
  open(at({ open: 2 }), { shows: ['data-refresh="2"', '検索結果', 'Bing・AI なし', '生の &lt;結果&gt;', '<span>javascript:alert(1)</span>', 'AI が下見をしています'], hides: ['href="javascript:', '選んだ記事をブックマークする'] }),
  open(at({ open: 3 }), { shows: ['下見の文', '詳しい調査を続けています', 'https://p.test/'] }), open(at({ open: 6 }), { shows: ['「始めたばかり」を検索しています'] }),
  open(at({ open: 4 }), { shows: ['失敗しました: 読めません &lt;x&gt;'], hides: ['このディグから雲を作る'] }), both('GET', '/api/dig/999', undefined, { path: at({ open: 999 }), shows: ['id="dig-result"></section>'] }), both('GET', '/api/dig/x', undefined, { path: at({ open: 'x' }), shows: ['id="dig-result"></section>'] }),
  open(at({ open: 5 }), { shows: ['<span>javascript:alert(1)</span>'], hides: ['href="javascript:'] }),
  open(at({ word: '<b>語', source: '元 & 題', theme: 'GPU & 描画', open: 1 }), { shows: ['&lt;b&gt;語 について </textarea>', 'autofocus', '「元 &amp; 題」から', 'テーマ「GPU &amp; 描画」の中'] }),
  open(at({ cloud: 1 }), { shows: ['🌐 根の雲 &lt;1&gt;', '雲の要約', '関係の薄い語も出す (1)', '&lt;b&gt;語&lt;/b&gt;</a>', '雲のつながり', 'GPU →</span>', '子の雲 A</a>', 'cloud=1&amp;', '/ui/dig?cloud=2'], hides: ['>薄い語</a>', '兄弟の雲をまとめる'] }),
  open(at({ cloud: 1, dropped: 1 }), { shows: ['>薄い語</a>', '関係の薄い語を隠す'] }), open(at({ cloud: 2 }), { shows: ['⬆ 親の雲', '語「GPU」から', '兄弟の雲をまとめる (1)'] }),
  open(at({ cloud: 4 }), { shows: ['語を抜き出しています', 'data-refresh="4"'] }), open(at({ cloud: 5 }), { shows: ['失敗しました: 語が無い'] }), both('GET', '/api/wordcloud/999', undefined, { path: at({ cloud: 999 }), shows: ['id="dig-cloud"></section>'] }),
  open(`/ui/words?${new URLSearchParams({ word: 'GPU', source: '雲', dig: at({ cloud: 1 }), cloud: 1 })}`, { shows: ['この雲とつないで登録', 'href="/ui/dig?cloud=1&amp;word=GPU&amp;source=%E9%9B%B2"'] }),
  open(`/ui/words?${new URLSearchParams({ word: 'GPU', dig: 'https://evil.test/ui/dig?' })}`, { shows: ['href="/ui/dig?word=GPU"'], hides: ['evil', 'この雲と'] }),
];

const start = (body, form, screen = {}, note) => both('POST', '/api/dig', body, { path: `${HOME}/start`, form, ...screen }, note);
const asked = (name, reply) => `${name}\n${replyMark(reply)}`;
const CHANGING = [
  start({ query: asked('続きを調べる', FOUND), search_engine: 'bing', theme: 'GPU & 描画' }, { query: ` ${asked('続きを調べる', FOUND)}\n`, engine: 'bing', theme: 'GPU & 描画', cloud: '' }, { shows: ['テーマ: <b>GPU &amp; 描画</b>', 'value="bing" selected', '🔎 続きを調べる'] }), allJobsDone,
  open(at({ open: 8 }), { shows: ['<b>まとめ', '記事 3'] }),
  start({ query: asked('新しいテーマの話', FOUND), search_engine: 'default' }, { query: asked('新しいテーマの話', FOUND), engine: 'default', theme: 'GPU & 描画', fresh: '1' }, { shows: ['テーマ: <b>'], hides: ['テーマ: <b>GPU'] }, '別テーマ'), allJobsDone,
  start({ query: asked('失敗する', 'JSON でない'), search_engine: 'default' }, { query: asked('失敗する', 'JSON でない'), engine: '', theme: '' }), allJobsDone, open(at({ open: 10 }), { shows: ['失敗しました: '] }),
  open(`${HOME}/start`, { form: { query: ' \n ', theme: '' }, status: 400, shows: ['調べたいことを書いてください'] }),

  both('POST', '/api/dig/1/save', { urls: ['https://found.test/1', 'https://found.test/3'] }, { path: `${HOME}/1/save?open=1`, form: { urls: ['https://found.test/1', 'https://found.test/3'] }, shows: ['件をブックマークしました', '🔎 済んだ'] }), allJobsDone,
  open(`${HOME}/1/save?open=1`, { form: { x: '1' }, status: 400, shows: ['記事を選んでください'] }),

  { screen: { path: `${HOME}/1/dictionary?open=1`, form: { x: '1' }, shows: ['もう辞書にあります。説明を、このディグのまとめで書き換えますか？', 'value="replace"', '🔎 済んだ'] }, note: '書き換える前に聞く' },
  both('POST', '/api/dictionary/1/links', { source_kind: 'dig', source_id: 1 }, { path: `${HOME}/1/dictionary?open=1`, form: { known: 'keep' }, shows: ['にディグをつなぎました'] }),
  both('POST', '/api/dictionary/upsert-from-source', { term: '済んだ <調査>', source_kind: 'dig', source_id: 1, definition: FOUND.summary }, { path: `${HOME}/1/dictionary`, form: { known: 'replace' }, shows: ['にディグをつなぎました'] }),
  both('POST', '/api/dictionary/upsert-from-source', { term: '消す方', source_kind: 'dig', source_id: 7, definition: '' }, { path: `${HOME}/7/dictionary`, form: { x: '1' }, shows: ['「消す方」を辞書に追加しました'] }),
  both('POST', '/api/dictionary/upsert-from-source', { term: '済んだ <調査>', source_kind: 'dig', source_id: 1, definition: FOUND.summary }, { path: `${HOME}/1/dictionary`, form: { x: '1' }, shows: ['にディグをつなぎました'] }, '同じ説明なら聞かない'),
  both('GET', '/api/dig/999', undefined, { path: `${HOME}/999/dictionary`, form: { x: '1' }, status: 404 }),

  { screen: { path: `${HOME}/7/delete?open=7&theme=x`, form: { confirm: 'このディグを削除しますか？\n「消す方」' }, shows: ['このディグを削除しますか？', 'はい'] }, note: '確かめるまで消さない' },
  both('DELETE', '/api/dig/7', undefined, { path: `${HOME}/7/delete?open=7`, form: { x: '1' }, shows: ['削除しました', 'id="dig-result"></section>'], hides: ['消えるテーマ'] }),
  both('DELETE', '/api/dig/999', undefined, { path: `${HOME}/999/delete`, form: { x: '1' }, status: 404 }), both('DELETE', '/api/dig/6', undefined, { path: `${HOME}/6/delete?open=5`, form: { x: '1' }, shows: ['🔎 staging のこと'] }),

  both('POST', '/api/wordcloud', { origin: 'dig', digId: 5 }, { path: `${HOME}/5/cloud?open=5`, form: { x: '1' }, shows: ['🌐 staging のこと'] }), allJobsDone, open(at({ cloud: 6 }), { shows: ['雲の要約'] }),
  both('POST', '/api/wordcloud', { origin: 'dig', digId: 5, parentCloudId: 2, parentWord: '同期' }, { path: `${HOME}/5/cloud?${new URLSearchParams({ open: 5, parent: 2, via: '同期' })}`, form: { x: '1' }, shows: ['語「同期」から'] }), allJobsDone,
  both('POST', '/api/wordcloud', { origin: 'dig', digId: 4 }, { path: `${HOME}/4/cloud`, form: { x: '1' }, status: 400, shows: ['dig status: error'] }),
  both('POST', '/api/wordcloud/merge', { cloudIds: [2, 3] }, { path: `${HOME}/cloud/merge?cloud=2`, form: { x: '1' }, shows: ['雲をまとめました', '合体元:', '子の雲 B</a>', '🌐 merged: '] }),
  open(`${HOME}/cloud/merge?cloud=1`, { form: { x: '1' }, status: 400, shows: ['まとめられる兄弟の雲がありません'] }),

  both('POST', '/api/wordcloud/validate-word', { word: `薄い語 ${replyMark({ related: false, reason: '<別>の話' })}`, context: '雲の要約' }, { path: `${HOME}/cloud/word?cloud=1&theme=T`, form: { word: ` 薄い語 ${replyMark({ related: false, reason: '<別>の話' })} ` }, shows: ['関係が薄いようです', '&lt;別&gt;の話', 'それでも掘る', 'name="parent" value="1"'] }),
  both('POST', '/api/wordcloud/validate-word', { word: '読めない', context: '雲の要約' }, { path: `${HOME}/cloud/word?cloud=1`, form: { word: '読めない' }, shows: ['関係が薄いようです'] }),
  start({ query: '薄い語', search_engine: 'brave', theme: 'T' }, { query: '薄い語', engine: 'brave', theme: 'T', cloud: '1', parent: '1', via: '薄い語' }, { shows: ['parent=1', '🌐 根の雲'] }, 'それでも掘る'), allJobsDone,

  both('POST', '/api/dictionary/upsert-from-source', { term: '同期', source_kind: 'cloud', source_id: 2, notes: 'via cloud: 子の雲 A' }, { path: '/ui/words/link', form: { word: '同期', cloud: '2' }, from: at({ cloud: 2 }), shows: ['この雲とつなぎました'] }),
  both('POST', '/api/dictionary/upsert-from-source', { term: '新語', source_kind: 'cloud', source_id: 1, notes: 'via cloud: 根の雲 <1>' }, { path: '/ui/words/link', form: { word: '新語', cloud: '1' }, shows: ['「新語」を辞書に登録しました'] }),
  both('POST', '/api/dictionary/2/links', { source_kind: 'cloud', source_id: 1 }, { path: '/ui/words/link', form: { word: 'GPU', cloud: '1' }, shows: ['この雲とつなぎました'] }, '書いてあるメモは消さない'),
];

export async function setup() {
  const llm = await startFakeApi();
  const related = { ...FOUND, related: true, reason: '' };
  const own = `関係のある語 ${replyMark(related)}`;
  // C++ 版の 1 つのフォームが、Node 版の 2 つの要求 (確かめて、掘る) にあたる
  const digOwn = [
    both('POST', '/api/wordcloud/validate-word', { word: own, context: '雲の要約' }, { path: HOME }, '確かめ'),
    start({ query: own, search_engine: 'default' }, undefined, { path: `${HOME}/cloud/word?cloud=1`, form: { word: own }, shows: ['関係のある語', 'parent=1'] }, '関係があれば、そのまま掘る'), allJobsDone,
  ];
  return { requests: [...LOOKING, ...CHANGING, ...digOwn], seed: seedWith(llm), env: { MEMORIA_DUCKDUCKGO_BASE: NO_SEARCH, MEMORIA_BING_BASE: NO_SEARCH, NODE_OPTIONS: `--import ${shim}` }, check: () => llm.unpaired(), stop: async () => { llm.close(); } };
}

/** 全文検索の番号は、並んで走る仕事の順で変わる */
export function fixRow(table, row) {
  const kept = fixScreenRow(table, table === 'clever_search_sources' ? { ...row, id: 0 } : row);
  return kept && maskRow(kept);
}
