// 用語の辞書と、図に出さない語
import { refusedAs } from '../lib/compare.mjs';

export const seed = (db) => db.exec(`
  INSERT INTO dictionary_entries (id, term, definition, notes, created_at, updated_at) VALUES
    (1, 'GPU', '描く装置', NULL, '2025-01-01 00:00:00', '2025-01-01 00:00:00'), (2, 'シェーダー', NULL, 'GPU で動く', '2025-01-02 00:00:00', '2025-01-03 00:00:00'), (3, '100%', '', '', '2025-01-03 00:00:00', '2025-01-02 00:00:00');
  INSERT INTO dictionary_links (entry_id, source_kind, source_id, added_at) VALUES (1, 'dig', 5, '2025-01-01 00:00:00'), (1, 'cloud', 2, '2025-01-02 00:00:00'), (2, 'bookmark', 1, '2025-01-01 00:00:00');
  INSERT INTO user_stopwords (word, lower, created_at) VALUES ('The', 'the', '2025-01-01 00:00:00'), ('こと', 'こと', '2025-01-02 00:00:00'), ('THE', 'the', '2025-01-03 00:00:00')`);

const call = (method, path, body) => ({ method, path: encodeURI(path), ...(body === undefined ? {} : { body }) });
const post = (path, body) => call('POST', path, body);
// 名前の重なりと空の名前、null の番号、壊れた語は、C++ 版だけが理由を付けて断る
const refusals = [
  ...[[409, { term: '描画装置' }], [400, { term: '' }]].map(([status, body]) => refusedAs(status, call('PATCH', '/api/dictionary/2', body))),
  ...[['/api/dictionary/1/links', { source_kind: 'dig', source_id: null }], ['/api/dictionary/upsert-from-source', { term: 'y', source_kind: 'bookmark', source_id: null }]].map(([path, body]) => refusedAs(400, post(path, body))),
  refusedAs(400, { method: 'DELETE', path: '/api/stopwords/100%25' }),
];
const list = { path: '/api/dictionary', note: '作った秒で並ぶ', rewrite: (body) => JSON.stringify(JSON.parse(body).items.sort((a, b) => a.id - b.id)) };
const words = { path: '/api/stopwords', rewrite: (body) => JSON.stringify(JSON.parse(body).items.sort((a, b) => (a.word < b.word ? -1 : 1))) };
const from = (body) => post('/api/dictionary/upsert-from-source', body);

export const requests = [
  ...['', '?q=GPU', '?q=gpu', '?q= 描く ', '?q=%25', '?q=', '?q=無い'].map((query) => call('GET', `/api/dictionary${query}`)),
  ...['1', '2', '3', '99', 'x', '1.0'].map((id) => call('GET', `/api/dictionary/${id}`)),
  ...[{}, 'null', { term: ' ' }, { term: null }, { term: ' 新しい語 ', definition: ' 説明 ', notes: 5 }, { term: '新しい語' }, { term: 'GPU', definition: '書き直し' }, { term: 'GPU', definition: null, notes: '' }, { term: 5 }, { term: ['a', null, 1] }, { term: { x: 1 } }, { term: 'gpu' }]
    .map((body) => post('/api/dictionary', body)),
  ...[['1', { definition: null, notes: ' n ', term: ' 描画装置 ' }], ['1', {}], ['1', '壊れた'], ['1', { definition: 5, other: 'x' }], ['99', { term: 'x' }], ['x', {}]].map(([id, body]) => call('PATCH', `/api/dictionary/${id}`, body)),
  ...[['1', { source_kind: 'dig', source_id: 5 }], ['1', { source_kind: 'dig', source_id: '7' }], ['1', { source_kind: 'x', source_id: 7 }], ['1', { source_kind: 5, source_id: 7 }], ['1', { source_kind: 'dig' }], ['1', { source_kind: 'dig', source_id: 'x' }], ['99', {}], ['1', 'null']]
    .map(([id, body]) => post(`/api/dictionary/${id}/links`, body)),
  ...['?source_kind=dig&source_id=7', '?source_kind=dig&source_id=7', '?source_kind=dig', '?source_kind=dig&source_id=', '?source_kind=x&source_id=1', '', '?source_kind=dig&source_id=x'].map((query) => call('DELETE', `/api/dictionary/1/links${query}`)),
  ...[{}, 'null', { term: 'x' }, { term: 'x', source_kind: 'dig' }, { term: 'x', source_kind: 'note', source_id: 1 }, { term: 'x', source_kind: 'dig', source_id: 1 }, { term: ' x ', source_kind: 'cloud', source_id: '2', definition: 'd', notes: 'n' }, { term: 'x', source_kind: 'cloud', source_id: 2, notes: 5 }].map(from),
  ...['3', '3', '99', 'x'].map((id) => call('DELETE', `/api/dictionary/${id}`)),
  list,
  { path: '/api/stopwords' },
  ...[{}, 'null', { word: '  ' }, { word: ' ＡＢＣ Ä İ Ⅳ Ω K ǅ 𐐀 ' }, { word: 'こと' }, { word: 5 }, { word: '100%' }, { word: 'a/b' }, { word: ['a', 'b'] }].map((body) => post('/api/stopwords', body)),
  words,
  ...['THE', 'the', '無い', ' ａｂｃ ä i̇ ⅳ ω k ǆ 𐐨', 'KOTO', '100%2525'].map((word) => call('DELETE', `/api/stopwords/${word}`)),
  ...['a%2Fb', '%E3%81%93%E3%81%A8'].map((word) => ({ method: 'DELETE', path: `/api/stopwords/${word}` })),
  words,
  ...refusals,
];
