// 画面: データベース > 作業場所・アプリ・既知エンドポイント・プロジェクト
import { replyMark, saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';
import { fakeCommands } from '../lib/fake-commands.mjs';
import { both, fixRow as withoutScreens, open } from '../lib/screens.mjs';
import { setup as startRepos } from './repos.mjs';

const at = (tab) => `/ui/database/${tab}`;
const [PLACES, APPS, ENDPOINTS, REPOS] = ['workplace', 'apps', 'endpoints', 'projects'].map(at);

/** 分類の依頼文にはプロセス名が入るので、名前で返事を決める */
const MARKED = replyMark({ name: '分類した名前', kind: 'game', description: '説明' });

function seedWith(llm) {
  return (db) => {
    saveSettings(db, { 'llm.app_classify.provider': 'gamma', 'llm.gamma.base_url': `${llm.base}/scripted/v1` });
    const place = db.prepare('INSERT INTO work_locations (id, name, address, latitude, longitude, description, url, tags, wifi_ssids, is_home, shareable, radius_m, owner_user_name, created_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)');
    place.run(1, '自宅 <b>', '東京都 & 1', 35.7, 139.7, '静か\n</textarea>', 'https://a.test/?x=1&y=2', '電源, <i>', 'Home, "5G"', 1, 0, 30.5, null, '2026-01-01 00:00:00');
    place.run(2, '会社', null, null, null, null, 'javascript:alert(1)', null, null, 0, 1, null, '持ち主', '2026-01-02 00:00:00');
    place.run(3, '消すもの', '', 1, 2, '', '', '', '', 0, 0, null, null, '2026-01-03 00:00:00');
    const app = db.prepare('INSERT INTO applications (process_name, name, kind, description, user_edited, status, error, classified_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?)');
    app.run('Code', 'VS Code', 'work', 'エディタ <b>', 0, 'done', null, '2026-03-01 00:00:00'); app.run('a/b & 100%', '', null, null, 1, 'error', '前の <失敗>', null); app.run('待ち', null, 'odd', null, 0, 'pending', null, null); app.run(MARKED, null, null, null, 0, 'pending', null, null);
    db.exec("INSERT INTO app_samples (sampled_at, process_name, window_title, sample_interval_sec) VALUES ('2026-03-01 00:00:00', '待ち', '題名', 30)");
    const repo = db.prepare(`INSERT INTO repo_watch (id, provider, owner, name, html_url, sort_order, default_branch, open_pr_count, open_issue_count, last_commit_message, last_commit_url, last_commit_at, ci_status, ci_conclusion, ci_url, ci_workflow_name, ci_run_at, fetched_at, fetch_error)
      VALUES (?, 'github', 'o', ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)`);
    repo.run(5, 'full', 'https://github.com/o/full', 1, 'feat/日本 語', 60, 3, '件名 <b>', 'https://github.test/c', '2026-01-01T00:00:00Z', 'completed', 'failure', 'https://github.test/run', 'CI "x"', '2026-01-01T00:00:00Z', '2026-01-01 00:00:00', null);
    repo.run(6, 'missing', 'javascript:alert(1)', 2, null, null, null, null, null, null, null, null, null, null, null, null, '見つからない <x>');
    repo.run(7, 'empty', 'https://github.com/o/empty', 3, 'main', 0, 0, 'x', null, 'いつか', 'in_progress', null, null, null, null, null, null);
    const item = db.prepare("INSERT INTO repo_watch_items (repo_id, kind, number, title, html_url, state, author, updated_at) VALUES (5, ?, ?, ?, ?, 'open', ?, ?)");
    for (let i = 1; i <= 55; i += 1) item.run(i % 2 ? 'pr' : 'issue', i, i === 55 ? '題名 <i>' : `題名 ${i}`, i === 54 ? 'javascript:x' : `https://github.test/${i}`, i % 3 ? 'me' : null, `2026-01-01T00:${String(i).padStart(2, '0')}:00Z`);
  };
}

const post = { x: '1' };
const PLACE = { name: '', address: '', latitude: '', longitude: '', url: '', tags: '', wifi_ssids: '', radius_m: '', description: '' };
const place = (body) => ({ address: null, latitude: null, longitude: null, url: null, tags: null, wifi_ssids: null, is_home: false, description: null, shareable: false, radius_m: null, ...body });
const FULL = { name: '喫茶店', address: '東京', latitude: 35.5, longitude: 139.5, url: 'https://b.test/', tags: '静か, 電源', wifi_ssids: 'Cafe', is_home: true, description: '1\n2', radius_m: 40.5 };
const full = { name: ' 喫茶店 ', address: ' 東京', latitude: '35.5', longitude: '139.5', url: 'https://b.test/', tags: '静か, 電源 ', wifi_ssids: 'Cafe', is_home: 'on', description: ' 1\n2 ', radius_m: '40.5' };
const checkin = (latitude, longitude, screen) => both('POST', '/api/work-locations/checkin', { latitude, longitude }, { path: `${PLACES}/checkin`, form: { latitude: String(latitude), longitude: String(longitude) }, ...screen });
const geo = (isOn) => ({ method: 'PATCH', path: '/api/privacy/settings', body: { workplace_geo_enabled: isOn }, rewrite: () => '' });
const places = [
  both('GET', '/api/work-locations', undefined, { path: PLACES, shows: ['自宅 &lt;b&gt;', '🏠 自宅', '東京都 &amp; 1', '&lt;i&gt;', '📶 &quot;5G&quot;', '35.7000, 139.7000', 'query=35.7%2C139.7', 'by 持ち主', '位置は未登録', '<span>javascript:alert(1)</span>', 'href="https://a.test/?x=1&amp;y=2"', 'ここで作業中', 'checkin.js'], hides: ['href="javascript'] }),
  open(`${PLACES}?open=1`, { shows: ['作業場所を変更', 'data-place="name"', 'name="is_home" checked', 'value="30.5"', '静か\n&lt;/textarea&gt;', 'value="Home, &quot;5G&quot;"', 'action="/ui/database/workplace/1/delete"'] }), open(`${PLACES}?open=2`, { shows: ['name="latitude" value=""', 'value="javascript:alert(1)"'] }),
  open(`${PLACES}?open=new`, { shows: ['作業場所を追加', 'action="/ui/database/workplace/add"'], hides: ['data-at-once', '/delete"'] }), open(`${PLACES}?open=here`, { shows: ['data-at-once'] }), open(`${PLACES}?open=99`, { shows: ['class="detail" hidden'] }),
  checkin(35.7, 139.7, { shows: ['📍 自宅 &lt;b&gt; (0m)'] }), checkin(10, 10, { shows: ['近くに登録した作業場所がありません'] }), open(`${PLACES}/checkin`, { form: { latitude: '', longitude: '' }, status: 400, shows: ['現在地を取れませんでした'] }),
  both('POST', '/api/work-locations', place(FULL), { path: `${PLACES}/add`, form: { ...PLACE, ...full }, shows: ['場所を追加しました', '喫茶店'] }), both('POST', '/api/work-locations', place({ name: '名前だけ' }), { path: `${PLACES}/add`, form: { ...PLACE, name: '名前だけ', latitude: 'x', radius_m: '-3' } }), open(`${PLACES}/add`, { form: { ...PLACE, name: ' ' }, status: 400, shows: ['名前を入力してください'] }),
  both('PATCH', '/api/work-locations/2', place({ name: '直した', radius_m: 200, is_home: true }), { path: `${PLACES}/2/save`, form: { ...PLACE, name: '直した', radius_m: '200', is_home: 'on' }, shows: ['保存しました'] }), both('PATCH', '/api/work-locations/1', place(FULL), { path: `${PLACES}/1/save`, form: { ...PLACE, ...full, is_home: 'on' } }), both('PATCH', '/api/work-locations/99', place({ name: 'x' }), { path: `${PLACES}/99/save`, form: { ...PLACE, name: 'x' }, status: 404 }),
  open(`${PLACES}/3/delete`, { form: { confirm: 'この場所を削除しますか？' }, shows: ['この場所を削除しますか？'] }), both('DELETE', '/api/work-locations/3', undefined, { path: `${PLACES}/3/delete`, form: post, shows: ['削除しました'], hides: ['消すもの'] }), both('DELETE', '/api/work-locations/3', undefined, { path: `${PLACES}/3/delete`, form: post, status: 404 }),
  geo(false), open(PLACES, { shows: ['判定は切られています'], hides: ['ここで作業中', 'checkin.js'] }), checkin(35.7, 139.7, { status: 403 }), geo(true),
];

/** 経路の名前は 2 度戻されるので、% の入った名前は 2 回直して送る */
const twice = (name) => encodeURIComponent(encodeURIComponent(name));
const app = (name, body, screen) => both('PATCH', `/api/activity/applications/${twice(name)}`, body, { path: `${APPS}/save`, form: { process_name: name, ...body }, from: `${APPS}?q=x&open=${encodeURIComponent(name)}`, shows: ['アプリを保存しました'], ...screen });
const apps = [
  both('GET', '/api/activity/applications', undefined, { path: APPS, shows: ['4 件', 'VS Code', 'エディタ &lt;b&gt;', '💼 仕事', '分類失敗', '✎ 編集済み', '分類待ち', '(未分類)', 'odd', 'open=a%2Fb+%26+100%25'] }), open(`${APPS}?q=vs+co`, { shows: ['1 件', 'value="vs co"'], hides: ['分類待ち'] }), open(`${APPS}?q=zzz`, { shows: ['当てはまるアプリはありません'] }),
  open(`${APPS}?open=${encodeURIComponent('a/b & 100%')}`, { shows: ['a/b &amp; 100%', '分類失敗 (前の &lt;失敗&gt;)', 'value="" selected'] }), open(`${APPS}?open=Code`, { shows: ['2026/3/1 9:00:00', 'value="work" selected'] }), open(`${APPS}?open=none`, { shows: ['class="detail" hidden'] }),
  app('Code', { name: '直した', kind: 'creative', description: '1\n2' }, { from: `${APPS}?open=Code`, shows: ['アプリを保存しました', '直した', '🎨 クリエイティブ'] }), app('a/b & 100%', { name: '', kind: '', description: '' }),
  both('POST', `/api/activity/applications/${twice('待ち')}/classify-now`, undefined, { path: `${APPS}/classify`, form: { process_name: '待ち' }, from: `${APPS}?open=${encodeURIComponent('待ち')}`, status: 502, shows: ['id="failure"'] }),
  both('POST', `/api/activity/applications/${twice(MARKED)}/classify-now`, undefined, { path: `${APPS}/classify`, form: { process_name: MARKED }, from: `${APPS}?open=${encodeURIComponent(MARKED)}`, shows: ['分類し直しました', '分類した名前', '🎮 ゲーム'] }),
];

const register = (key, note) => ({ method: 'POST', path: '/api/packet-monitor/registered', body: { key, note } });
const removeKey = (key, screen) => both('DELETE', `/api/packet-monitor/registered/${encodeURIComponent(key)}`, undefined, { path: `${ENDPOINTS}/remove`, form: { key }, ...screen });
const endpoints = [
  open(ENDPOINTS, { shows: ['まだ登録した宛先はありません', 'はじめから入っている辞書', 'IP の範囲', 'ホスト名の終わり'] }), register('example.test', 'メモ <b>'), register('10.0.0.2'), register('名前 /?#'),
  open(ENDPOINTS, { shows: ['example.test', 'メモ &lt;b&gt;', '名前 /?#', '「名前 /?#」の登録を削除しますか？'] }), removeKey('example.test', { shows: ['「example.test」を削除しました'], hides: ['メモ &lt;b&gt;'] }), removeKey('名前 /?#'),
  { path: '/api/packet-monitor/registered' },
];

const repos = [
  both('GET', '/api/repos', undefined, { path: REPOS, shows: ['o/full', '✗ 失敗', 'CI &quot;x&quot;', '🔃 PR 60', '⭕ Issue 3', '件名 &lt;b&gt;', '⚠ 見つからない &lt;x&gt;', '🔃 PR —', '実行中', 'いつか', 'トークンが未設定'], hides: ['href="javascript'] }),
  open(`${REPOS}?open=5`, { shows: ['#55 題名 &lt;i&gt;', '新しい 50 件です', 'data-load="/ui/database/projects/5/commits"', '<span>#54 題名 54</span>'], hides: ['href="javascript'] }), open(`${REPOS}?open=7`, { shows: ['開いている PR と Issue はありません'] }), open(`${REPOS}?open=99`, { shows: ['class="detail" hidden'] }),
  open(`${REPOS}/5/commits`, { shows: ['<code>sha1</code>', '件名 1', '人1'] }), open(`${REPOS}/6/commits`, { shows: ['id="repo-commits"', 'class="failure"'] }), both('GET', '/api/repos/99/commits', undefined, { path: `${REPOS}/99/commits`, status: 404 }),
  both('POST', '/api/repos', { url: 'o/odd' }, { path: `${REPOS}/add`, form: { url: ' o/odd ' }, shows: ['リポを追加しました', 'o/odd'] }), both('POST', '/api/repos', { url: 'o/full' }, { path: `${REPOS}/add`, form: { url: 'o/full' }, status: 409, shows: ['登録済みです'] }), both('POST', '/api/repos', { url: 'https://gitlab.com/a/b' }, { path: `${REPOS}/add`, form: { url: 'https://gitlab.com/a/b' }, status: 400 }), open(`${REPOS}/add`, { form: { url: ' ' }, status: 400, shows: ['owner/name を入力してください'] }),
  both('POST', '/api/repos/5/refresh', undefined, { path: `${REPOS}/5/refresh`, form: post, from: `${REPOS}?open=5`, shows: ['更新しました', '件名 0'] }), both('POST', '/api/repos/99/refresh', undefined, { path: `${REPOS}/99/refresh`, form: post, status: 404 }),
  open(`${REPOS}/7/delete`, { form: { confirm: '「o/empty」を一覧から外しますか？' }, shows: ['「o/empty」を一覧から外しますか？'] }), both('DELETE', '/api/repos/7', undefined, { path: `${REPOS}/7/delete`, form: post, shows: ['一覧から外しました'], hides: ['o/empty'] }), both('POST', '/api/repos/refresh', undefined, { path: `${REPOS}/refresh`, form: post, shows: ['全部のリポを更新しました'] }),
];

export async function setup() {
  const [github, llm, commands] = [await startRepos(), await startFakeApi(), fakeCommands({ iwgetid: { output: { '-r': 'Home\n', '-ar': '' } } })];
  return {
    requests: [...places, ...apps, ...endpoints, ...repos], seed: seedWith(llm), env: { ...commands.env, ...github.env },
    fixRow: (table, row) => { const shown = withoutScreens(table, row); return shown && github.fixRow(table, shown); },
    stop: async () => { llm.close(); commands.stop(); await github.stop(); },
  };
}

const nothing = (name, requests) => ({ name, setup: async () => ({ seed: () => {}, requests, stop: async () => {} }) });
export const variants = [nothing('empty', [open(PLACES, { shows: ['まだ登録された場所がありません'] }), open(APPS, { shows: ['まだアプリがありません'] }), open(REPOS, { shows: ['まだリポがありません', 'トークンが未設定'] })])];
