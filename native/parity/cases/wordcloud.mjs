// ワードクラウド: ブックマークとディグの結果から LLM に作らせる仕事、まとめ、親子の図、元のページ。返事は材料の文に書いた印で決める
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

import { ECHO_CLAUDE, replyMark, saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';
import { allJobsDone, maskRow, maskUnreadable } from '../lib/waiting.mjs';

const word = (name, weight, more = {}) => ({ word: name, weight, sources: 1, kept: true, reason: '', ...more });
const GOOD = {
  summary: ' 要約 ',
  words: [word(' GPU ', 99.5), word('軽い', 0), word('重い', 1000), word('文字', '12.5', { sources: '3.9' }), word('数でない', 'x', { sources: 'x' }), word('', 5), word('無い', undefined, { sources: -5, kept: undefined, reason: undefined }),
    word('除く', -3, { kept: false, reason: ' 関係が薄い ' }), word('null', null, { sources: null, kept: null, reason: null }), word(5, true), '文字列', word('𝕏', 1e999, { sources: 0 }), word('半分', 2.5)],
};
const DIG_RESULT = (reply, count = 2) => JSON.stringify({ query: 'q', summary: `概観 ${replyMark(reply)}`, sources: Array.from({ length: count }, (_, index) => ({ url: `https://dig.test/${index}`, title: index === 1 ? '' : `出典 ${index}`, snippet: `抜き書き${'😀'.repeat(150)}`, topics: ['a', 'b'] })) });
// 分類ごとに、LLM の返事を変える
const REPLIES = {
  普通: GOOD, 囲み: `\`\`\`\n${JSON.stringify(GOOD)}\n\`\`\``, 壊れた: `分かりません {"summary": 無し} ${'。'.repeat(600)}`, 語が無い: { summary: 'x', words: 'x' }, null入り: { words: [null] }, null: 'null', 配列: '```json\n[1]\n```', 空: '',
};
const CATEGORIES = Object.keys(REPLIES);
const HTML = `<html><body><p>本文 ${replyMark(GOOD)}</p><script>x</script>${'長い本文。'.repeat(4000)}</body></html>`;

const result = (words, more = {}) => JSON.stringify({ summary: `まとめ${words.length}`, words, ...more });
const CLOUDS = [
  // id, origin, dig, bookmark, parent, parent_word, label, status, result
  [1, 'bookmarks', null, null, null, null, '根', 'done', result([word('GPU', 60), word('ＡＩ', 50), word('Σ', 3, { kept: false, reason: '先の理由' }), word('同じ重さ1', 10), word('同じ重さ2', 10), word('7', 20), word('残さない', 99, { kept: false }), word('6 番目', 1)])],
  [2, 'dig', 1, null, 1, 'GPU', '枝', 'done', result([word(' gpu ', 45.4, { sources: 4 }), word('ａｉ', 1, { kept: false, reason: '後の理由' }), word('σ', 3, { kept: false, reason: '後' }), word('', 5), word('数でない', 'x', { sources: 'x' })])],
  [3, 'bookmark', null, 100, 1, 'AI', '', 'done', result(Array.from({ length: 90 }, (_, index) => word(`語${index}`, index)))],
  [4, 'merged', null, null, 2, '2,3', 'まとめ', 'done', result([word('x', 1)], { merged_from: [{ id: 2, label: '枝' }, { id: 1, label: '根' }, { id: 3, label: '' }, { id: 999, label: '無い' }, { id: 4, label: '自分' }] })],
  [5, 'dig', 999, null, 4, null, '元が消えた', 'done', '{oops'],
  [6, 'bookmark', null, 100, 2, 'x', '途中', 'pending', null],
  [7, 'bookmarks', null, null, 5, 'y', '遠い', 'done', result([])],
  [8, 'bookmarks', null, null, 7, 'z', 'もっと遠い', 'done', result([])],
  [9, 'dig', 2, null, 888, null, '親が消えた', 'done', result([word('a', 1)])],
  [10, 'dig', null, null, null, null, '元を持たない', 'error', null],
];

const seedWith = (api) => (db, dir) => {
  mkdirSync(join(dir, 'html'), { recursive: true });
  writeFileSync(join(dir, 'html', 'page.html'), HTML);
  db.exec(`INSERT INTO app_settings (key, value) VALUES ('llm.cloud_extract.provider', 'gamma'), ('llm.cloud_validate.provider', 'gamma'), ('llm.gamma.base_url', '${api.base}/scripted/v1')`);
  const bookmark = db.prepare("INSERT INTO bookmarks (id, url, title, html_path, summary, status, created_at, updated_at) VALUES (?, ?, ?, ?, ?, 'done', ?, '2025-01-01 00:00:00')");
  const category = db.prepare('INSERT INTO bookmark_categories (bookmark_id, category) VALUES (?, ?)');
  const at = (minute) => `2025-01-01 0${Math.floor(minute / 60)}:${String(minute % 60).padStart(2, '0')}:00`;
  CATEGORIES.forEach((name, index) => {
    bookmark.run(index + 1, `https://a.test/${index}`, `分類の印 ${name}`, 'none.html', `要約 ${replyMark(REPLIES[name])}`, at(index));
    category.run(index + 1, name);
    category.run(index + 1, 'みんな');
  });
  for (let index = 0; index < 90; index += 1) bookmark.run(100 + index, `https://b.test/${index}`, index === 1 ? '' : `題名 ${index}`, index === 0 ? 'page.html' : 'none.html', index % 3 === 0 ? null : '長い要約😀'.repeat(200), at(200 - index));
  const dig = db.prepare("INSERT INTO dig_sessions (id, query, status, result_json, created_at) VALUES (?, ?, ?, ?, '2025-01-01 00:00:00')");
  [['済んだ調査', 'done', DIG_RESULT(GOOD)], ['出典が多い', 'done', DIG_RESULT(GOOD, 40)], ['途中', 'pending', null], ['出典なし', 'done', '{"summary":"x","sources":[]}'], ['壊れた', 'done', '{oops']]
    .forEach((row, index) => dig.run(index + 1, ...row));
  const cloud = db.prepare("INSERT INTO word_clouds (id, origin, origin_dig_id, origin_bookmark_id, parent_cloud_id, parent_word, label, status, result_json, created_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, '2025-01-01 00:00:00')");
  for (const row of CLOUDS) cloud.run(...row);
};

const post = (path, body, extra = {}) => ({ method: 'POST', path, body, ...extra });
const get = (...paths) => paths.map((path) => ({ path }));
const ids = ['1', '2', '3', '4', '5', '6', '7', '8', '9', '10', '99', 'x', '1.0'];
const validate = (word, reply, extra) => post('/api/wordcloud/validate-word', { word, context: `文脈 ${replyMark(reply)}` }, extra);

const READS = [
  ...get('/api/wordcloud'), ...ids.map((id) => ({ path: `/api/wordcloud/${id}` })), ...ids.map((id) => ({ path: `/api/wordcloud/${id}/graph` })), ...ids.map((id) => ({ path: `/api/wordcloud/${id}/siblings` })),
  ...['0', '1', '2', '1.5', '-1', '9', 'x', ''].map((radius) => ({ path: `/api/wordcloud/2/graph?radius=${radius}` })),
  ...get('/api/bookmarks/100/wordcloud', '/api/bookmarks/101/wordcloud', '/api/bookmarks/999/wordcloud', '/api/bookmarks/x/wordcloud', '/api/bookmarks/100'),
];
const STARTS = [
  ...['null', '壊れた', '0', '""', '[]', '"文字"', {}, { origin: 'merged' }, { origin: 'bookmarks', category: '無い' }, { origin: 'dig' }, { origin: 'dig', digId: 'x' }, { origin: 'dig', digId: 3 }, { origin: 'dig', digId: 4 }, { origin: 'dig', digId: 5 }].map((body) => post('/api/wordcloud', body)),
  ...CATEGORIES.map((category) => post('/api/wordcloud', { origin: 'bookmarks', category, parentCloudId: 1, parentWord: 'GPU' })),
  post('/api/wordcloud', { origin: 'bookmarks' }), post('/api/wordcloud', { origin: 'bookmarks', category: '', parentCloudId: '1', parentWord: 5 }), post('/api/wordcloud', { origin: 'bookmarks', category: 'みんな' }),
  post('/api/wordcloud', { origin: 'dig', digId: 1, parentCloudId: 2.5 }), post('/api/wordcloud', { origin: 'dig', digId: '2' }),
  ...['100', '101', '1', '999', 'x'].map((id) => post(`/api/bookmarks/${id}/wordcloud`, undefined)),
];
const MERGES = [
  {}, 'null', { cloudIds: 'x' }, { cloudIds: [1] }, { cloudIds: [1, 'x'] }, { cloudIds: [1, 6] }, { cloudIds: [1, 5, 99] }, { cloudIds: [1, 2] }, { cloudIds: ['2', '1', 3], label: ' 名前 ' }, { cloudIds: [1, 1, null], label: ' ' },
  { cloudIds: [4, 2, 9, 8], label: '長'.repeat(300) }, { cloudIds: Array(60).fill(3), label: 5 },
].map((body) => post('/api/wordcloud/merge', body));
const VALIDATIONS = [
  ...[{}, 'null', { word: 'x' }, { word: 5, context: 'x' }].map((body) => post('/api/wordcloud/validate-word', body)),
  validate('語', { related: true, reason: ' はい ' }), validate('語', { related: 'false', reason: 5 }), validate('語', { related: 0 }), validate('', '```\n{"related": 1}\n```'), validate('語', '分かりません'), validate('語', '5'), validate('語', 'null'), validate('語', ''),
];

async function setupWith(requests) {
  const api = await startFakeApi();
  return { seed: seedWith(api), requests, fixRow: (_table, row) => maskRow(row), check: api.unpaired, stop: async () => api.close() };
}
export const setup = () => setupWith([
  ...READS, ...STARTS, { ...allJobsDone }, ...get('/api/wordcloud'), ...Array.from({ length: 16 }, (_, index) => ({ path: `/api/wordcloud/${11 + index}`, rewrite: maskUnreadable })), ...MERGES, ...get('/api/wordcloud/30', '/api/wordcloud/31', '/api/wordcloud/32'),
  ...VALIDATIONS,
]);
export const variants = [
  {
    name: 'claude-args', seed: (db) => { saveSettings(db, ECHO_CLAUDE); db.exec("INSERT INTO bookmarks (id, url, title, html_path) VALUES (1, 'https://a.test/', '題名', 'x')"); },
    requests: [post('/api/wordcloud', { origin: 'bookmarks' }), allJobsDone, ...get('/api/wordcloud/1'), post('/api/wordcloud/validate-word', { word: '語', context: '文脈' })],
  },
  {
    name: 'llm-fails',
    setup: async () => {
      const api = await startFakeApi();
      return {
        seed: (db, dir) => { seedWith(api)(db, dir); db.exec(`UPDATE app_settings SET value = '${api.base}/fails/v1' WHERE key = 'llm.gamma.base_url'`); },
        requests: [post('/api/wordcloud', { origin: 'bookmarks' }), { ...allJobsDone }, ...get('/api/wordcloud/11'), validate('語', '')],
        check: api.unpaired, stop: async () => api.close(),
      };
    },
  },
];
