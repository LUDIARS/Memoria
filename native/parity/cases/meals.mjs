// 食事: 写真の受け取り (大きさ・形・Exif)、場所の決め方、解析とカロリーの推定、後から足した品。返事は、写真か食品名に書いた印で決める
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

import { ECHO_CLAUDE, markedReply, replyMark, saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';
import { allJobsDone, maskUnreadable } from '../lib/waiting.mjs';
import { photoSamples } from '../photo-samples.mjs';
import { refused } from '../lib/compare.mjs';

const BOUNDARY = '----parity-photo';
const part = (disposition, body, type) => Buffer.concat([Buffer.from(`--${BOUNDARY}\r\nContent-Disposition: form-data; ${disposition}\r\n${type === undefined ? '' : `Content-Type: ${type}\r\n`}\r\n`), Buffer.from(body), Buffer.from('\r\n')]);
/** 写真 1 枚と文字の欄の multipart。 */
const form = (photo, fields = {}, { name = '昼ごはん.JPG', type = 'image/jpeg' } = {}) => ({
  headers: { 'content-type': `multipart/form-data; boundary=${BOUNDARY}` },
  body: Buffer.concat([...Object.entries(fields).map(([key, value]) => part(`name="${key}"`, value)), ...photo ? [part(`name="photo"; filename="${name}"`, photo, type)] : [], Buffer.from(`--${BOUNDARY}--\r\n`)]),
});

const DISH = { description: ' カレーと"サラダ" ', calories: 750.5, items: [{ name: 'カレー', calories: 600.4 }, { name: 'サラダ' }, { calories: 1 }, null, 'x', { name: 5 }, { name: '水', calories: '0' }],
  nutrients: { protein_g: 20.25, fat_g: 0, carbs_g: 100.04, fiber_g: -1, sugar_g: '5', sodium_mg: 1200 } };
const marked = (reply, photo = photoSamples[0]) => Buffer.concat([photo, Buffer.from(replyMark(reply))]);
const REPLIES = [DISH, '```json\n{"description":"囲み","calories":null,"items":"なし","nutrients":{}}\n```', '前置き {"description":5,"calories":"700","items":[],"nutrients":null} 後ろ', '食事には見えません', '', 'null', '[1]', '{"nutrients":[1],"calories":1e400,"items":{}}', `{"壊れた": ${'あ'.repeat(600)}`];

const PHOTO_NAME = /\b(\d+)-[0-9a-f]{8}\.(jpg|png|heic|webp)/g;
const mask = (text) => maskUnreadable(text.replace(PHOTO_NAME, '$1-<乱数>.$2').replace(/\/[^"\s]*\/(node|cpp)\/meals\//g, '<data>/meals/')
  .replace(/((?:vision|calorie) output is not JSON: )(?!Unexpected end|Cannot read)(?:(?!\\nRaw)(?:\\.|[^"\\]))*(\\nRaw \(first \d+\): (?:\\.|[^"\\]){0,60})(?:\\.|[^"\\])*/g, '$1<理由>$2'));
const fixRow = (table, row) => (table === 'meals' ? JSON.parse(mask(JSON.stringify(row))) : row);
const done = { ...allJobsDone, rewrite: (json) => mask(allJobsDone.rewrite(json)) };

/** 写真に書いた印か、食品名に書いた印で返事を決める。同じ端末の写真なので、依頼文にある番地から読める。 */
function replyTo(prompt) {
  const photo = /写真: @(.*)/.exec(prompt)?.[1];
  return markedReply(photo ? readFileSync(photo, 'latin1') : prompt);
}

const row = (id, more) => ({ id, photo_path: '', eaten_at: `2025-06-0${id % 9 + 1}T03:00:00.000Z`, ai_status: 'done', created_at: '2025-06-01 00:00:00', updated_at: '2025-06-01 00:00:00', ...more });
const seedWith = (settings) => (db, dir) => {
  saveSettings(db, settings);
  mkdirSync(join(dir, 'meals'), { recursive: true });
  const add = (values) => db.prepare(`INSERT INTO meals (${Object.keys(values).join(', ')}) VALUES (${Object.keys(values).map(() => '?').join(', ')})`).run(...Object.values(values));
  REPLIES.forEach((reply, index) => {
    writeFileSync(join(dir, 'meals', `${index + 1}-seed.jpg`), marked(reply));
    add(row(index + 1, { photo_path: `${index + 1}-seed.jpg`, ai_status: 'pending', description: '前の内容', calories: 5, ai_error: '前の失敗' }));
  });
  add(row(20, { photo_path: '消えた.png', ai_status: 'pending' }));
  add(row(21, { photo_path: '1-seed.jpg', description: '済み', calories: 300 }));
  add(row(22, { description: '手で入れた', user_corrected_calories: 100, additions_json: '[{"name":"りんご","calories":null,"added_at":"x","memo":[1]},{"name":"みかん","calories":45,"added_at":"y"}]' }));
  add(row(23, { description: '壊れた並び', additions_json: '{"a":1}', nutrients_json: '{"protein_g":1}' }));
  add(row(24, { description: '読めない並び', additions_json: '[1', calories: 10 }));
  const fix = db.prepare("INSERT INTO gps_locations (user_id, device_id, recorded_at, lat, lon) VALUES (?, 'd', ?, ?, ?)");
  for (const [user, at, lat, lon] of [['me', '2025-07-01T03:00:00.000Z', 35.1, 139.1], ['me', '2025-07-01T03:04:00.000Z', 35.2, 139.2], ['me', '2025-07-01T03:08:00.000Z', 35.3, 139.3], ['other', '2025-07-01T03:06:00.000Z', 1, 1], ['me', '2025-07-02T00:00:00.000Z', 0, 0]]) fix.run(user, at, lat, lon);
};

const estimate = (calories, more = {}) => replyMark({ calories, serving: '1 杯', confidence: 'high', nutrients: { protein_g: 3.14159 }, ...more });
const post = (path, body, more) => ({ method: 'POST', path, body, rewrite: mask, ...more });
const patch = (path, body, more) => ({ method: 'PATCH', path, body, rewrite: mask, ...more });
const get = (path, more) => ({ path, rewrite: mask, ...more });
const erase = (path) => ({ method: 'DELETE', path, rewrite: mask });
const manual = (body, note) => post('/api/meals/manual', body, { note });
const upload = (photo, fields, more, note) => post('/api/meals', undefined, { ...form(photo, fields, more), note });
const at = (index) => photoSamples[index];
const kept = '2025-01-02T03:04:05Z';

const requests = [
  done, get('/api/meals'),
  // 受け取り
  upload(marked(DISH), {}, undefined, 'Exif の日時と位置'), upload(marked(DISH, at(1)), { user_note: ' 覚え書き ', eaten_at: '2025-07-01T03:05:00Z', lat: '35.5', lon: ' 139.5 ' }), upload(marked('', Buffer.from('絵')), { eaten_at: '2025-07-01T03:02:00.000Z' }, undefined, '軌跡の間の点'),
  upload(marked('', Buffer.from('絵')), { eaten_at: '2025-07-01 12:06', lat: 'x', lon: '1' }), upload(Buffer.from('絵'), { eaten_at: '2025-07-01T03:13:00.001Z', lat: '', lon: '1' }), upload(Buffer.from('絵'), { eaten_at: '2025-07-02T00:05:00Z' }), upload(Buffer.from('絵'), { eaten_at: 'きのう', user_note: '  ' }, undefined, '読めない時刻'),
  ...[['a.png', 'x/y'], ['a.HEIF', ''], ['a.webp'], ['a.jpeg', 'image/png'], ['a', 'image/png'], ['a.gif', 'image/heif'], ['', 'image/webp'], ['../../外.png'], ['a%22b.png'], ['写真', 'IMAGE/HEIC'], ['a.png ', undefined]].map(([name, type]) => upload(marked(DISH, at(3)), {}, { name, type }, name)),
  ...[4, 6, 7, 8, 21, 30, 40].map((index) => upload(at(index), {}, undefined, `${index} 番の写真`)),
  done,
  // 断る
  post('/api/meals', '{}', { headers: { 'content-type': 'application/json' } }), post('/api/meals'), post('/api/meals', 'a=1&photo=x', { headers: { 'content-type': 'application/x-www-form-urlencoded; charset=utf-8' } }), post('/api/meals', undefined, form(null, { photo: '文字' })), post('/api/meals', undefined, form(null)), post('/api/meals', undefined, form('')),
  post('/api/meals', 'x', { headers: { 'content-type': 'multipart/form-data' } }), post('/api/meals', '--b\r\n途中', { headers: { 'content-type': 'multipart/form-data; boundary=b' } }), upload(Buffer.alloc(12 * 1024 * 1024 + 1), {}, undefined, '大きすぎる'), upload(Buffer.alloc(12 * 1024 * 1024, 'x'), { eaten_at: kept }, undefined, '上限ちょうど'),
  refused({ method: 'POST', path: '/api/meals', headers: { ...form('x').headers, origin: 'https://other.example' }, body: form(null).body }),
  // 手で入れる
  manual({ description: ` かけうどん ${estimate(400.6)}`, eaten_at: '2025-07-01T03:03:00Z', user_note: ' メモ ' }), manual({ description: '数つき', calories: 123.5, lat: 1.5, lon: -2, eaten_at: '2025-01-01T00:00:00+09:00' }), manual({ description: '文字の数', calories: ' 0x10 ', user_note: 5 }), manual({ description: '読めない数', calories: 'たくさん', lat: '1', lon: 2, eaten_at: kept }),
  manual({ description: `推定できない ${estimate(null)}`, eaten_at: kept }), manual({ description: `読めない返事 ${replyMark('わかりません')}`, eaten_at: kept }), manual({ description: `null ${replyMark('null')}`, eaten_at: kept }), manual({ description: '空の数', calories: '', eaten_at: 5 }), manual({ description: '負の数', calories: -0.5, eaten_at: kept }),
  manual({ description: '  ' }), manual({}), manual([]), manual('"x"'), manual('だめ'), manual('null'), manual({ description: 5 }), done,
  // 直す
  patch('/api/meals/21', { user_note: ' a ', user_corrected_description: ' b ', user_corrected_calories: 12.5, eaten_at: '2025-02-03 04:05', lat: 1, lon: 2, description: '変えられない', photo_path: '../x' }), patch('/api/meals/21', { user_note: '', user_corrected_calories: '5', eaten_at: 'x', lat: null, lon: 3 }), patch('/api/meals/21', { lat: null, lon: null }), patch('/api/meals/21', {}), patch('/api/meals/21', []), patch('/api/meals/21', 'x'),
  patch('/api/meals/21', { user_corrected_description: `直した ${estimate(222)}`, user_corrected_calories: null }), done, patch('/api/meals/21', { user_corrected_description: `直した ${estimate(222)}`, user_corrected_calories: null }, { note: '同じ内容' }), done,
  patch('/api/meals/22', { user_corrected_description: `直した ${estimate(222.5, { nutrients: null })}`, user_corrected_calories: null }), done, patch('/api/meals/22', { user_corrected_description: ' ', user_corrected_calories: null }, { note: '元の内容で推定' }), done, patch('/api/meals/999', {}), patch('/api/meals/abc', {}),
  // 後から足した品
  post('/api/meals/22/additions', { name: ` 牛乳 ${estimate(137)}` }), done, post('/api/meals/22/additions', { name: 'パン', calories: '200.5', added_at: '2025-03-04T05:06:07Z' }), post('/api/meals/23/additions', { name: `水 ${estimate(0)}`, calories: null, added_at: 'x' }), post('/api/meals/24/additions', { name: 'あ'.repeat(200), calories: 'x' }), done,
  post('/api/meals/22/additions', { name: 'あ'.repeat(201) }), post('/api/meals/22/additions', { name: `${'あ'.repeat(199)}😀` }), post('/api/meals/22/additions', { name: ' ' }), post('/api/meals/22/additions', []), post('/api/meals/22/additions', 'x'), post('/api/meals/999/additions', { name: 'x' }),
  patch('/api/meals/22/additions/0', { name: ` ${'い'.repeat(300)} `, calories: 1.5, added_at: '2025-03-04' }), patch('/api/meals/22/additions/1', { name: '', calories: null, added_at: 5 }), patch('/api/meals/22/additions/1', { calories: '7' }), patch('/api/meals/22/additions/1', { calories: '' }), patch('/api/meals/22/additions/1', []), patch('/api/meals/22/additions/1', 'x'),
  ...['9', '-1', '1.5', 'x', '1e0', '%20'].flatMap((index) => [patch(`/api/meals/22/additions/${index}`, 'x'), erase(`/api/meals/22/additions/${index}`)]), patch('/api/meals/999/additions/0', {}), erase('/api/meals/22/additions/0'), erase('/api/meals/23/additions/0'), erase('/api/meals/23/additions/0'), erase('/api/meals/999/additions/0'),
  // 見る
  ...['1', '1.0', '0', 'x', '-1', '999', '21', '22', '20'].flatMap((id) => [get(`/api/meals/${id}`), get(`/api/meals/${id}/photo`)]), { method: 'HEAD', path: '/api/meals/1/photo' }, get('/api/meals/2/photo', { headers: { range: 'bytes=0-3' } }),
  ...['?limit=3', '?limit=2&offset=1', '?limit=9999', '?limit=0', '?limit=-1', '?limit=x', '?limit=1.5', '?offset=-3&limit=1', '?offset=x', '?from=2025-06-05&to=2025-07-01T03:02:00.000Z', '?from=&to=2025-06-02', '?to=2000'].map((query) => get(`/api/meals${query}`)),
  // やり直しと削除
  post('/api/meals/3/reanalyze'), post('/api/meals/20/reanalyze'), post('/api/meals/999/reanalyze'), done, erase('/api/meals/1'), erase('/api/meals/1'), erase('/api/meals/20'), erase('/api/meals/22'), erase('/api/meals/x'), get('/api/meals'),
];

const everyRoute = [get('/api/meals'), get('/api/meals/1'), get('/api/meals/1/photo'), upload(marked(DISH, at(1)), { eaten_at: kept }), manual({ description: 'うどん', eaten_at: kept }), patch('/api/meals/22', { user_corrected_description: 'x', user_corrected_calories: null }), post('/api/meals/22/additions', { name: 'x', added_at: kept }), patch('/api/meals/22/additions/0', {}), erase('/api/meals/22/additions/0'), post('/api/meals/21/reanalyze'), erase('/api/meals/22'), done];

export async function setup() {
  const api = await startFakeApi({ replyTo, mask });
  const gamma = Object.fromEntries(['meal_vision', 'meal_calorie'].map((task) => [`llm.${task}.provider`, 'gamma']));
  return { seed: seedWith({ ...gamma, 'llm.gamma.base_url': `${api.base}/custom/v1` }), requests, check: api.unpaired, stop: async () => api.close() };
}
export { fixRow };
export const files = ['meals'];
export const variants = [
  { name: 'claude', seed: seedWith(ECHO_CLAUDE), requests: [done, get('/api/meals'), manual({ description: 'うどん 1 杯', eaten_at: kept }), done] },
  { name: 'hidden', seed: seedWith({ ...ECHO_CLAUDE, 'features.meals.visible': '0' }), requests: [done, ...everyRoute] },
  { name: 'disabled', seed: seedWith({ ...ECHO_CLAUDE, 'features.meals.enabled': '0' }), requests: [done, ...everyRoute] },
  { name: 'by-hand', seed: seedWith({ ...ECHO_CLAUDE, 'features.meals.auto_vision': '0' }), requests: [done, ...everyRoute] },
];
