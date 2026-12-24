// 画面: 食事。同じ操作を Node 版は API へ、C++ 版はフォームで送り、終わりの DB と写真が同じことを確かめる
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

import { ECHO_CLAUDE, markedReply, replyMark, saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';
import { fixRow as fixFailures } from '../lib/screens.mjs';
import { allJobsDone } from '../lib/waiting.mjs';
import { photoSamples } from '../photo-samples.mjs';

export const files = ['meals'];

const LIST = '/ui/meals';
const BOUNDARY = '----parity-meal';
const DISH = { description: '読み取った <b>カレー</b>', calories: 700, items: [], nutrients: {} };
const marked = (reply, photo) => Buffer.concat([photo, Buffer.from(replyMark(reply))]);
const PLAIN = Buffer.from('Exif の無い絵');

const maskName = (text) => text.replace(/\b(\d+)-[0-9a-f]{8}\.(jpg|png|heic|webp)/g, '$1-<乱数>.$2');
export function fixRow(table, row) {
  return table === 'meals' ? JSON.parse(maskName(JSON.stringify(row))) : fixFailures(table, row);
}

/** 前の画面が FormData で送っていた写真 */
function photoBody(photo, fields, type = 'image/jpeg') {
  const part = (disposition, body, more = '') => Buffer.concat([Buffer.from(`--${BOUNDARY}\r\nContent-Disposition: form-data; ${disposition}\r\n${more}\r\n`), Buffer.from(body), Buffer.from('\r\n')]);
  return {
    headers: { 'content-type': `multipart/form-data; boundary=${BOUNDARY}` },
    body: Buffer.concat([part('name="photo"; filename="a.jpg"', photo, `Content-Type: ${type}\r\n`), ...Object.entries(fields).map(([name, value]) => part(`name="${name}"`, value.replace(/\n/g, '\r\n'))), Buffer.from(`--${BOUNDARY}--\r\n`)]),
  };
}

const row = (id, more) => ({ id, photo_path: '', eaten_at: `2025-06-0${id}T03:04:05.000Z`, ai_status: 'done', created_at: '2025-06-01 00:00:00', updated_at: '2025-06-01 00:00:00', ...more });
const seedWith = (settings) => (db, dir) => {
  saveSettings(db, settings);
  mkdirSync(join(dir, 'meals'), { recursive: true });
  writeFileSync(join(dir, 'meals', '1-seed.jpg'), marked(DISH, photoSamples[0]));
  const add = (values) => db.prepare(`INSERT INTO meals (${Object.keys(values).join(', ')}) VALUES (${Object.keys(values).map(() => '?').join(', ')})`).run(...Object.values(values));
  add(row(1, { photo_path: '1-seed.jpg', description: 'AI の <script>答え</script>', calories: 500, lat: 35.123456, lon: 139.5, location_label: '店 "あ" & い', location_source: 'gps_track', user_note: '覚え\n書き' }));
  add(row(2, { description: '手で入れた', user_corrected_description: '直した', user_corrected_calories: 100, calories: 90, additions_json: '[{"name":"りんご & 梨","calories":null,"added_at":"2025-06-02T04:00:00.000Z"},{"name":"みかん","calories":45,"added_at":"y"}]' }));
  add(row(3, { photo_path: 'none.jpg', ai_status: 'error', ai_error: '読めません <b>' }));
  add(row(4, { photo_path: 'none.jpg', ai_status: 'error', ai_error: 'x', additions_json: '[1' }));
  add(row(5, { description: '日付の境目', eaten_at: '2025-06-04T15:00:00.000Z' }));		// 日本では 6/5 の 0 時
  add(row(6, { description: '推定の効くもの', user_corrected_calories: 120, eaten_at: '2025-05-06T03:00:00.000Z' }));
};

const open = (path, more = {}) => ({ screen: { path, ...more } });
/** API の要求と、同じことをするフォーム */
const both = (method, path, body, screen, note) => ({ method, path, body, screen, note });
const upload = (photo, fields, form, more = {}) => ({
  method: 'POST', path: '/api/meals', ...photoBody(photo, fields), note: '写真',
  screen: { path: `${LIST}/new/photo`, form, files: { photo: { filename: 'a.jpg', type: 'image/jpeg', content: photo } }, shows: ['登録しました'], ...more },
});
const noPhoto = { photo: { filename: '', type: 'application/octet-stream', content: '' } };

const LOOKING = [
  open(LIST, { shows: ['AI の &lt;script&gt;', '店 &quot;あ&quot; &amp; い', '500 kcal', '145 kcal', 'りんご &amp; 梨', '— kcal', '解析失敗', '読めません &lt;b&gt;', '写真の解析が続けて失敗', '2025/6/1 12:04:05', '写真なし', '6 / 6 件表示中', 'src="/api/meals/1/photo"', 'https://www.google.com/maps?q=35.123456,139.5'], hides: ['<script>答え', 'もっと表示'] }),
  open(`${LIST}?date=2025-06-05`, { shows: ['id="meal-5"', '1 / 1 件表示中', 'value="2025-06-05"'], hides: ['id="meal-4"'] }), open(`${LIST}?date=2025-06-04`, { shows: ['id="meal-4"'], hides: ['id="meal-5"'] }), open(`${LIST}?date=2020-01-01`, { shows: ['この日の食事の記録はありません'] }), open(`${LIST}?date=x&offset=x`, { shows: ['id="meal-5"'] }), open(`${LIST}?offset=4`, { shows: ['id="meal-1"'], hides: ['id="meal-2"'] }),
  open(`${LIST}/1`, { shows: ['id="meal-1"'], hides: ['id="meal-2"'] }), both('GET', '/api/meals/99', undefined, { path: `${LIST}/99`, status: 404, shows: ['id="failure"'] }),
  open(`${LIST}/new/photo`, { shows: ['enctype="multipart/form-data"', 'name="eaten_at" value=""', '地図の鍵'], hides: ['data-map-box'] }), open(`${LIST}/new/manual`, { shows: ['required>'], hides: ['name="eaten_at" value=""'] }),
  open(`${LIST}/1/edit`, { shows: ['AI の &lt;script&gt;', 'value="2025-06-01T12:04"', 'value="35.123456"', 'value="500"', '覚え\n書き</textarea>'], hides: ['name="estimate"'] }), open(`${LIST}/6/edit`, { shows: ['name="estimate" value="1" checked'] }), open(`${LIST}/2/edit`, { shows: ['直した</textarea>', 'value="100"'], hides: ['name="estimate"'] }),
  open(`${LIST}/2/additions/0/edit`, { shows: ['value="りんご &amp; 梨"'] }), open(`${LIST}/2/additions/2/edit`, { status: 404 }), open(`${LIST}/2/additions/x/edit`, { status: 404 }), open(`${LIST}/2/additions/new`, { shows: ['>追加</button>'] }),
];

const edit = (id, body, form, more = {}, note) => both('PATCH', `/api/meals/${id}`, body, { path: `${LIST}/${id}/save`, form, from: `${LIST}?date=2025-06-0${id}`, shows: ['保存しました', `value="2025-06-0${id}"`], ...more }, note);
/** 1 番を開いたときの欄 */
const FIRST = { description: 'AI の <script>答え</script>', eaten_at: '2025-06-01T12:04', lat: '35.123456', lon: '139.5', calories: '500', user_note: '覚え\n書き' };
const CHANGING = [
  // 前の画面は、空欄を null で送っていて、AI の内容に戻す・メモを消す、が効かなかった
  open(`${LIST}/1/save`, { form: FIRST, shows: ['保存しました', '店 &quot;あ&quot;'] }),
  edit(1, { user_note: '2 行\nのメモ' }, { ...FIRST, user_note: '2 行\nのメモ ' }, {}, '場所とカロリーは、触っていなければそのまま'),
  edit(1, { eaten_at: '2025-06-01T23:30' }, { ...FIRST, eaten_at: '2025-06-01T23:30', user_note: '2 行\nのメモ' }),
  edit(1, { lat: 1.5, lon: -2 }, { ...FIRST, eaten_at: '2025-06-01T23:30', lat: '1.5', lon: '-2', user_note: '2 行\nのメモ' }),
  edit(1, { lat: null, lon: null, user_note: '' }, { ...FIRST, eaten_at: '2025-06-01T23:30', lat: '', lon: '', user_note: '' }, { shows: ['保存しました', '場所不明'] }),
  edit(1, { user_corrected_description: `うどん ${replyMark({ calories: 333 })}`, user_corrected_calories: null }, { ...FIRST, description: ` うどん ${replyMark({ calories: 333 })}`, eaten_at: '', lat: '', lon: '', user_note: '' }, {}, '写真のカロリーはそのまま。栄養素だけ推定し直す'), allJobsDone, open(`${LIST}/1`, { shows: ['500 kcal'] }),
  both('PATCH', '/api/meals/6', { user_corrected_description: `丼 ${replyMark({ calories: 640 })}`, user_corrected_calories: null }, { path: `${LIST}/6/save`, form: { description: `丼 ${replyMark({ calories: 640 })}`, eaten_at: '', lat: '', lon: '', calories: '120', estimate: '1', user_note: '' }, shows: ['保存しました'] }, '推定し直す'), allJobsDone, open(`${LIST}/6`, { shows: ['640 kcal'] }),
  edit(1, { user_corrected_description: 'そば', user_corrected_calories: 250.5 }, { description: 'そば', eaten_at: '', lat: '', lon: '', calories: '250.5', user_note: '' }, {}, '入れた数が先'),
  edit(1, { user_corrected_description: '', user_corrected_calories: null }, { description: '', eaten_at: '', lat: '', lon: '', calories: '', user_note: '' }, { shows: ['AI の &lt;script&gt;'] }, '空欄で AI の答えに戻す'), allJobsDone,
  edit(2, { user_corrected_description: '数はそのまま' }, { description: '数はそのまま', calories: '100', user_note: '' }, {}, '推定し直さない'),
  open(`${LIST}/1/save`, { form: { ...FIRST, lat: '1', lon: '' }, status: 400, shows: ['両方とも'] }), both('GET', '/api/meals/99', undefined, { path: `${LIST}/99/save`, form: FIRST, status: 404 }),

  both('POST', '/api/meals/manual', { description: `ラーメン ${replyMark({ calories: 800 })}`, eaten_at: '2025-06-06T12:30', lat: 35.5, lon: 139.25, user_note: '1\n2' }, { path: `${LIST}/new/manual`, form: { description: ` ラーメン ${replyMark({ calories: 800 })} `, eaten_at: '2025-06-06T12:30', lat: '35.5', lon: '139.25', calories: '', user_note: ' 1\n2 ' }, from: `${LIST}?date=2025-06-06`, shows: ['登録しました', 'ラーメン'] }), allJobsDone,
  both('POST', '/api/meals/manual', { description: '水', calories: 0 }, { path: `${LIST}/new/manual`, form: { description: '水', eaten_at: '', lat: '', lon: '', calories: '0', user_note: '' }, from: `${LIST}/new/manual`, shows: ['登録しました', 'id="meal-5"'] }),
  open(`${LIST}/new/manual`, { form: { description: ' ', eaten_at: '' }, status: 400, shows: ['内容を入力'] }), open(`${LIST}/new/manual`, { form: { description: 'x', lat: 'x', lon: '1' }, status: 400, shows: ['両方とも'] }),
  upload(marked(DISH, photoSamples[0]), {}, { description: '', eaten_at: '', lat: '', lon: '', calories: '', user_note: '' }), allJobsDone, open(LIST, { shows: ['読み取った &lt;b&gt;カレー'] }),
  upload(marked(DISH, PLAIN), { eaten_at: '2025-06-07T08:00', lat: '35.25', lon: '139.75', user_note: 'a\nb' }, { description: '', eaten_at: '2025-06-07T08:00', lat: '35.25', lon: '139.75', calories: '', user_note: 'a\r\nb' }, { from: `${LIST}?date=2025-06-07`, shows: ['登録しました', '2025/6/7 8:00:00'] }), allJobsDone,
  open(`${LIST}/new/photo`, { form: { description: 'x' }, files: noPhoto, status: 400, shows: ['写真を選んでください'] }), open(`${LIST}/new/photo`, { form: { lat: '1', lon: '' }, files: { photo: { filename: 'a.jpg', type: 'image/jpeg', content: PLAIN } }, status: 400, shows: ['両方とも'] }),

  both('POST', '/api/meals/2/additions', { name: `牛乳 ${replyMark({ calories: 137 })}` }, { path: `${LIST}/2/additions/new`, form: { name: ` 牛乳 ${replyMark({ calories: 137 })}`, calories: '' }, from: `${LIST}?date=2025-06-02`, shows: ['追加しました', '牛乳'] }), allJobsDone, open(`${LIST}/2`, { shows: ['137 kcal'] }),
  both('POST', '/api/meals/2/additions', { name: 'パン', calories: 200.4 }, { path: `${LIST}/2/additions/new`, form: { name: 'パン', calories: '200.4' }, shows: ['追加しました'] }), open(`${LIST}/2/additions/new`, { form: { name: ' ', calories: '1' }, status: 400, shows: ['食べたものを入力'] }),
  both('PATCH', '/api/meals/2/additions/1', { name: 'みかん 2 つ', calories: 90 }, { path: `${LIST}/2/additions/1/save`, form: { name: 'みかん 2 つ', calories: '90' }, shows: ['保存しました'] }), both('PATCH', '/api/meals/2/additions/3', { name: 'パン', calories: null }, { path: `${LIST}/2/additions/3/save`, form: { name: 'パン', calories: '' }, shows: ['保存しました'] }),
  both('PATCH', '/api/meals/2/additions/9', { name: 'x', calories: null }, { path: `${LIST}/2/additions/9/save`, form: { name: 'x', calories: '' }, status: 400 }),
  { screen: { path: `${LIST}/2/additions/0/delete`, form: { confirm: 'この追加項目を削除しますか？' }, shows: ['はい'] }, note: '確かめるまで消さない' }, both('DELETE', '/api/meals/2/additions/0', undefined, { path: `${LIST}/2/additions/0/delete`, form: { x: '1' }, shows: ['削除しました'], hides: ['りんご'] }),
];

const LAST = [
  both('POST', '/api/meals/1/reanalyze', undefined, { path: `${LIST}/1/reanalyze`, form: {}, shows: ['もう一度解析します'] }), allJobsDone, both('POST', '/api/meals/99/reanalyze', undefined, { path: `${LIST}/99/reanalyze`, form: {}, status: 404 }),
  { screen: { path: `${LIST}/3/delete`, form: { confirm: 'この食事記録を削除しますか？' }, shows: ['はい'] }, note: '確かめるまで消さない' }, both('DELETE', '/api/meals/3', undefined, { path: `${LIST}/3/delete`, form: { x: '1' }, from: `${LIST}/3`, shows: ['削除しました'], hides: ['id="meal-3"'] }), both('DELETE', '/api/meals/3', undefined, { path: `${LIST}/3/delete`, form: { x: '1' }, status: 404 }),
];

export async function setup() {
  const api = await startFakeApi({ replyTo: (prompt) => { const photo = /写真: @(.*)/.exec(prompt)?.[1]; return markedReply(photo ? readFileSync(photo, 'latin1') : prompt); }, mask: (text) => maskName(text).replace(/\/[^"\s]*\/(node|cpp)\/meals\//g, '<data>/meals/') });
  const gamma = Object.fromEntries(['meal_vision', 'meal_calorie'].map((task) => [`llm.${task}.provider`, 'gamma']));
  return { seed: seedWith({ ...gamma, 'llm.gamma.base_url': `${api.base}/custom/v1` }), requests: [...LOOKING, ...CHANGING, ...LAST], check: api.unpaired, stop: async () => api.close() };
}

export const variants = [
  { name: 'hidden', seed: seedWith({ ...ECHO_CLAUDE, 'features.meals.visible': '0' }), requests: [open(LIST, { shows: ['食事を表示しない設定'], hides: ['id="meal-1"', 'data-tab="meals"'] }), both('GET', '/api/meals/1', undefined, { path: `${LIST}/1`, status: 403 })] },
  { name: 'disabled', seed: seedWith({ ...ECHO_CLAUDE, 'features.meals.enabled': '0' }), requests: [open(LIST, { shows: ['食事を記録しない設定', 'id="meal-1"'] }), both('POST', '/api/meals/manual', { description: 'x' }, { path: `${LIST}/new/manual`, form: { description: 'x' }, status: 403 }), { method: 'POST', path: '/api/meals', ...photoBody(PLAIN, {}), screen: { path: `${LIST}/new/photo`, form: { description: 'x' }, files: { photo: { filename: 'a.jpg', type: 'image/jpeg', content: PLAIN } }, status: 403 } }] },
  { name: 'map', seed: seedWith({ ...ECHO_CLAUDE, 'maps.api_key': 'AIza-<k>' }), requests: [open(`${LIST}/new/manual`, { shows: ['data-map-box', '地図で選ぶ'], hides: ['AIza-'] })] },
];
