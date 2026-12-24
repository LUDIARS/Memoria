// 設定とはじめての案内の画面の JS の確かめ (ui-script.mjs が読む)
import assert from 'node:assert/strict';

import { saveSettings } from './fake-llm-api.mjs';

const forgetGuide = (window) => window.localStorage.removeItem('memoria.tutorial.shown');
const change = (page, selector, value) => {
  const field = page.$(selector);
  field.value = value;
  field.dispatchEvent(new page.window.Event('change', { bubbles: true }));
};
const submit = (page, action) => page.$(`form[action="${action}"]`).requestSubmit();

/** until(条件, 何を待つか) は ui-script.mjs のもの */
export const settingChecks = (until) => ({
  'はじめての案内: 初めての端末でだけ誘い、閉じれば、次からは出ない': async (open) => {
    const page = await open('/ui/queue', forgetGuide);
    await until(() => !page.$('#popup').hidden, '誘いが出る');
    assert.match(page.$('#popup').textContent, /6 枚で案内します/);
    assert.equal(page.window.location.pathname, '/ui/queue');
    page.click('#popup [data-dismiss].button');
    assert.equal(page.$('#popup').hidden, true);
    assert.equal(page.window.localStorage.getItem('memoria.tutorial.shown'), '1');
    const again = await open('/ui/queue');
    assert.equal(again.requests.some((request) => request.includes('/invite')), false);
  },
  'はじめての案内: 1 枚ずつ進み、ブラウザに合った番地と通知の様子を出す': async (open) => {
    const page = await open('/ui/tutorial', (window) => { forgetGuide(window); window.Notification = { permission: 'denied' }; });
    assert.match(page.$('#notice-permission').textContent, /断ってあります/);
    page.click('.guide-buttons a[data-part]');
    await until(() => page.$('.guide-step.active').textContent.startsWith('2.'), '次へ進む');
    assert.match(page.window.location.search, /step=2/);
    page.click('.guide-bar a:nth-child(3)');
    await until(() => page.$('#extension-page'), '3 枚目へ進む');
    assert.equal(page.$('#copy-extension-page').hidden, !page.$('#extension-page').textContent.includes('://'));
    assert.equal(page.requests.some((request) => request.includes('/invite')), false);
  },
  '設定: LLM を替えると、その LLM のモデルだけが残る': async (open, db) => {
    const page = await open('/ui/settings/ai', () => saveSettings(db, {}));
    const usable = () => page.all('[name="model.dig"] optgroup').filter((group) => !group.disabled).map((group) => group.dataset.provider);
    assert.deepEqual(usable(), ['claude']);
    page.$('[name="model.dig"]').value = 'opus';
    change(page, '[name="provider.dig"]', 'gemini');
    assert.deepEqual([usable(), page.$('[name="model.dig"]').value], [['gemini'], '']);
    page.$('[name="model.dig"]').value = 'gemini-2.5-pro';
    submit(page, '/ui/settings/ai/models');
    await until(() => page.$('#notices .notice'), '保存する');
    assert.deepEqual(['provider', 'model'].map((key) => db.prepare('SELECT value FROM app_settings WHERE key = ?').get(`llm.dig.${key}`).value), ['gemini', 'gemini-2.5-pro']);
  },
  '設定: デスクトップ版の窓の中でだけ、自動起動を出す': async (open) => {
    assert.equal((await open('/ui/settings/privacy')).$('#desktop').hidden, true);
    const set = [];
    const page = await open('/ui/settings/privacy', (window) => { window.memoria = { getAutoLaunch: async () => true, setAutoLaunch: async (isOn) => { set.push(isOn); } }; });
    await until(() => !page.$('#desktop').hidden, '枠が出る');
    assert.equal(page.$('#desktop input').checked, true);
    page.click('#desktop input');
    assert.deepEqual(set, [false]);
  },
  '帰宅と出発: 1 つを保存しても、ほかの知らせの書きかけは残る。消すと一覧から消える': async (open, db) => {
    const rule = (id) => ({ id, name: `知らせ ${id}`, enabled: true, event: 'depart', includeTasks: false, destinations: [{ kind: 'line' }] });
    saveSettings(db, { 'features.home_presence.rules': JSON.stringify([rule('a'), rule('b')]) });
    const page = await open('/ui/settings/home');
    page.$('#rule-b [name="message"]').value = '書きかけ';
    page.$('#rule-a [name="name"]').value = '直した';
    page.$('#rule-a form').requestSubmit();
    await until(() => page.$('#rule-a summary b').textContent === '直した', '1 つ目を保存する');
    assert.equal(page.$('#rule-b [name="message"]').value, '書きかけ');
    page.$('#rule-a form.inline').requestSubmit();
    await until(() => !page.$('#rule-a'), '1 つ目を消す');
    assert.deepEqual(page.window.asked, ['「直した」を消しますか？']);
    assert.ok(page.$('#rule-b'));
  },
});
