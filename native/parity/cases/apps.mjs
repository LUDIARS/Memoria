// 使ったアプリ・遊んだゲーム・仕事の時間と、アプリの辞書。前面の窓は偽の xdotool が教える
import { fileURLToPath } from 'node:url';

import { replyMark, startFakeApi } from '../lib/fake-llm-api.mjs';
import { inUtc, makeRandom, sqlTime } from '../lib/samples.mjs';

const fakeBin = fileURLToPath(new URL('../fixtures/desktop-bin', import.meta.url));
const DAY = '2026-03-05';
const APPS = ['Code', 'chrome', 'BG3', 'Discord', '日本語 アプリ', 'steam:10', '100%', 'a/b', 'unlisted'];

export function seed(db) {
  const random = makeRandom(11);
  const sample = db.prepare('INSERT INTO app_samples (sampled_at, process_name, window_title, sample_interval_sec) VALUES (?, ?, ?, ?)');
  const start = Date.parse(`${DAY}T00:00:00Z`);
  for (let i = 0; i < 900; i++) sample.run(sqlTime(start - 12 * 3_600_000 + i * 173_000), random.pick(APPS), random.pick([null, '窓', `題名 ${i}`]), random.pick([5, 30, 31, 600]));
  const app = db.prepare('INSERT INTO applications (process_name, name, kind, description, icon_url, user_edited, status, error, classified_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)');
  app.run('Code', 'VS Code', 'work', 'エディタ', null, 0, 'done', null, '2026-03-01 00:00:00');
  app.run('chrome', 'Chrome', 'browser', null, null, 0, 'done', null, '2026-03-02 00:00:00');
  app.run('BG3', '', 'game', null, null, 0, 'done', null, '2026-03-02 00:00:00');
  app.run('steam:10', 'Steam の名前', 'game', 'x', 'http://icon.test/a.png', 1, 'done', null, null);
  app.run('Discord', null, 'work', null, null, 0, 'error', '前の失敗', '2026-03-04 00:00:00');
  app.run('日本語 アプリ', '名前', null, null, null, 0, 'pending', null, null);
  const steam = db.prepare('INSERT INTO steam_activity (sampled_at, appid, name, playtime_2weeks_min, playtime_forever_min, img_icon_url) VALUES (?, ?, ?, ?, ?, ?)');
  const at = (hour, minute = 0) => sqlTime(start + (hour * 60 + minute) * 60_000);
  steam.run(at(1), 10, 'appid:10', 5, 100, null); steam.run(at(3), 10, 'appid:10', 65, 160, 'icon10');
  steam.run(at(2), 20, '増えない', 30, 500, null); steam.run(at(4), 20, '増えない', 30, 500, null);
  steam.run(at(2), 30, '遊んでいない', 0, 500, null); steam.run(at(2), 40, '記録なし', null, null, null);
  steam.run(at(5), 50, '減った', 12, 90, 'i'); steam.run(at(5, 30), 50, '減った', 12, 80, null);
  steam.run(at(6), 60, '一度だけ', 7, 7, null); steam.run(at(-20), 60, '前の日', 1, 1, null);
  const cache = db.prepare('INSERT INTO steam_apps_cache (appid, name, header_image, type, short_desc, fetched_at, not_found) VALUES (?, ?, ?, ?, ?, ?, ?)');
  cache.run(10, '引いた名前', 'header10', 'game', null, '2026-03-01 00:00:00', 0); cache.run(20, '', 'header20', 'game', null, '2026-03-01 00:00:00', 0);
  cache.run(60, null, null, null, null, '2026-03-01 00:00:00', 1);
}

const byDay = ['apps', 'games', 'work-time'].flatMap((name) => ['', `?date=${DAY}`, '?date=2026-03-06', '?date=2026-3-5', '?date=', `?date=${DAY}x`, '?date=2020-01-01'].map((query) => ({ path: `/api/activity/${name}${query}` })));
const reads = [
  ...byDay, { path: '/api/activity/steam/recent' }, { path: '/api/activity/applications' },
  ...['', '?limit=3', '?limit=0', '?limit=-4', '?limit=1e9', '?limit=2.5', '?limit=x', '?limit='].map((query) => ({ path: `/api/activity/apps/recent${query}` })),
];
const edit = (name, body, note) => ({ method: 'PATCH', path: `/api/activity/applications/${name}`, body, note });
const setting = (body, note) => ({ method: 'PATCH', path: '/api/activity/settings', body, note });
const post = (path, extra) => ({ method: 'POST', path: `/api/activity/${path}`, ...extra });
const classified = { path: '/api/activity/applications', note: '分類が済むまで待つ', until: (body) => body.items.every((item) => item.status !== 'pending' || item.process_name === '日本語 アプリ') };
// 同じ秒に入った行の順は決まっていないので、番号の順に直して比べる
const byId = (text) => { const body = JSON.parse(text); return JSON.stringify({ ...body, items: body.items.sort((a, b) => a.id - b.id) }); };
const samples = (count) => ({ path: '/api/activity/apps/recent?limit=5', note: `${count} 行になるまで待つ`, rewrite: byId, until: (body) => body.items.filter((item) => item.id > 900).length === count });

const edits = [
  edit('Code', { name: '直した', kind: 'creative', description: '' }), edit('chrome', {}, '何も変えなくても、手で直した印が付く'), edit(encodeURIComponent('新しい'), { name: 5, kind: null, description: '説明' }),
  edit('%E6%97%A5%E6%9C%AC%E8%AA%9E%20%E3%82%A2%E3%83%97%E3%83%AA', { kind: 'game' }), edit('a%2Fb', { kind: 'other' }), edit('100%2525', { kind: 'work' }), edit('100%25', {}, '二度読みで壊れる名前'),
  edit('y', '壊れた'), edit('z', '[1]'),
];
const settings = [
  { path: '/api/activity/settings' }, setting({}), setting('壊れた'),
  setting({ app_sample_sec: 1, steam_interval_min: 1 }), setting({ app_sample_sec: 59.9, steam_interval_min: 1e9 }), setting({ app_sample_sec: 601, steam_interval_min: -5 }),
  setting({ app_sampling: 'true', app_sample_sec: '30', steam_api_key: 5, steam_id: null }),
  setting({ steam_api_key: '  dummy-key ', steam_id: ' 7656 ' }), setting({ steam_api_key: '', steam_id: '' }),
  { path: '/api/activity/settings' },
];

/** 前面の窓を読む場面。title の返事の印で、分類の結果が決まる */
function desktop(scene, title, requests, moreSettings = '') {
  return async () => {
    const api = await startFakeApi();
    return {
      requests,
      env: { PATH: `${fakeBin}:/usr/bin:/bin`, FAKE_FOREGROUND: scene, FAKE_TITLE: title },
      seed: (db) => {
        seed(db);
        db.exec(`INSERT INTO app_settings (key, value) VALUES ('llm.app_classify.provider', 'gamma'), ('llm.gamma.base_url', '${api.base}/scripted/v1')${moreSettings}`);
      },
      check: api.unpaired,
      stop: async () => api.close(),
    };
  };
}

const answer = replyMark({ name: ' 分類した名前 ', kind: 'Game', description: '説明' });
const turnedOn = ", ('features.activity.app_sampling.enabled', '1'), ('activity.app_sample_sec', '90')";
const withoutLegatus = (body) => { delete body.settings.legatus_enabled; return body; };
const once = post('apps/sample-now');
export const setup = desktop('ok', `  作業中 ${answer}`, [
  ...reads, ...edits, ...settings,
  once, samples(1), classified, once, samples(2),
  post('applications/Code/classify-now', { note: '題名が無いので、返事は空になる' }), post('applications/BG3/classify-now'), post('applications/%25/classify-now'), post(`applications/${encodeURIComponent(encodeURIComponent(answer))}/classify-now`),
  { path: '/api/activity/applications' },
]);
export const variants = [
  inUtc({ seed, requests: reads, setup: undefined }),
  { name: 'at-start', setup: desktop('ok', answer, [samples(1), classified, setting({ app_sample_sec: 120 }), samples(2), { method: 'PATCH', path: '/api/privacy/settings', body: { activity_app_sampling_enabled: true }, intended: withoutLegatus }, samples(3), setting({ app_sampling: false }), { path: '/api/activity/settings' }], turnedOn) },
  { name: 'bad-interval', setup: desktop('ok', '', [once, { path: '/api/activity/apps/recent?limit=3', note: '間隔が数でないので入らない' }, { path: '/api/activity/settings' }], ", ('activity.app_sample_sec', 'abc'), ('activity.steam_interval_min', '')") },
  ...['no-window', 'no-title', 'no-pid', 'bad-pid', 'no-process'].map((scene) => ({ name: scene, setup: desktop(scene, answer, [once, { path: '/api/activity/apps/recent?limit=2' }, classified]) })),
];
