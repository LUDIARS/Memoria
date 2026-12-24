// 画面: 設定 (AI・連携・プロフィール・プライバシー・Discord・帰宅と出発と LINE・手引き) と、はじめての案内
import { fileURLToPath } from 'node:url';

import { saveSettings } from '../lib/fake-llm-api.mjs';
import { both, fixRow as withoutScreens, open } from '../lib/screens.mjs';
import { setup as startGithub } from './diary-github.mjs';
import { startLine } from './line.mjs';

const [AI, API, PROFILE, PRIVACY, DISCORD, HOME, SETUP] = ['ai', 'api', 'profile', 'privacy', 'discord', 'home', 'setup'].map((tab) => `/ui/settings/${tab}`);
const GUIDE = '/ui/tutorial';
const SECRETS = ['openai-secret', 'line-secret', 'discord-secret', 'steam-secret', 'ghp_a', 'maps-secret'];
const press = { x: '1' };
const at = (page, path) => (path ? `${page}/${path}` : page);
const save = (page, path, form, screen) => ({ path: at(page, path), form: { ...press, ...form }, from: page, shows: ['id="notices"', '保存しました'], hides: SECRETS, ...screen });
const FLAGS = ['bookmarks_auto_summarize', 'page_metadata_auto_fetch', 'domain_catalog_auto_classify', 'meals_auto_vision', 'diary_auto_generate'];
const RECORDS = ['activity_app_sampling_enabled', 'activity_steam_enabled'];
/** names のうち on にあるものだけにチェックを付けた、API の本文とフォーム */
const flags = (names, on) => [Object.fromEntries(names.map((name) => [name, on.includes(name)])), Object.fromEntries(on.map((name) => [name, 'on']))];
const privacy = (body, screen) => both('PATCH', '/api/privacy/settings', body, screen);
const llm = (body, screen) => both('PATCH', '/api/llm/config', body, screen);

const RULES = [
  { id: 'shop', name: '買い物 <b>', enabled: true, event: 'depart', message: '', includeTasks: true, filter: { categories: ['買い物', '急ぎ'], deadline: 'all' }, sendWhenEmpty: false, destinations: [{ kind: 'line' }] },
  { id: 'back', name: 'おかえり', enabled: false, event: 'arrive', message: '"一言" & <i>', includeTasks: false, filter: { categories: ['all'], deadline: 'due_today_or_overdue' }, sendWhenEmpty: true, destinations: [{ kind: 'discord', channel: 'task' }, { kind: 'line' }] },
];
export function seed(db) {
  saveSettings(db, {
    'llm.openai.api_key': 'openai-secret', 'llm.dig.model': 'my <own>', 'llm.summarize.provider': 'gemini', 'llm.summarize.model': 'gemini-2.5-pro', 'llm.bin.claude': '/nonexistent/claude', 'diary.global_memo': 'メモ</textarea>\n2 行目', 'user.sex': 'male',
    'features.home_presence.config': '{"enabled":false}', 'features.home_presence.rules': JSON.stringify(RULES), 'features.line.channel_access_token': 'line-secret', 'features.line.to': `U${'1'.repeat(32)}`, 'task.categories.registered': '["買い物","<分類>"]',
    'steam.web_api_key': 'steam-secret', 'maps.api_key': 'maps-secret', 'features.discord.bot_token': 'discord-secret',
  });
}

const auto = (on) => { const [body, form] = flags([...FLAGS, ...RECORDS], on); return privacy(body, save(AI, 'auto', form)); };
/** 触った仕事だけを書く。ほかは今の値のまま送る (画面の表は、いつも全部を送る) */
const NOW = { summarize: ['gemini', 'gemini-2.5-pro'], dig: ['claude', 'my <own>'] };
const TASKS = ['summarize', 'dig', 'dig_preview', 'cloud_extract', 'plugin_llm'];
const models = (sent, kept) => {
  const all = Object.fromEntries(TASKS.map((task) => [task, NOW[task] ?? ['claude', '']]));
  const form = Object.fromEntries(Object.entries({ ...all, ...sent }).flatMap(([task, [provider, model]]) => [[`provider.${task}`, provider], [`model.${task}`, model]]));
  const tasks = Object.fromEntries(Object.entries({ ...all, ...sent, ...kept }).map(([task, [provider, model]]) => [task, { provider, model }]));
  Object.assign(NOW, sent, kept);
  return llm({ tasks }, save(AI, 'models', form));
};
const ai = [
  open(AI, { shows: ['📚 ブックマークの要約', 'name="provider.summarize"', 'value="gemini-2.5-pro" selected', '<option value="my &lt;own&gt;" selected>', 'data-models-of="provider.dig"', 'value="/nonexistent/claude"', 'settings.js', 'name="bookmarks_auto_summarize" checked'], hides: [...SECRETS, 'task_review', 'task_triage'] }),
  auto(['bookmarks_auto_summarize', 'activity_steam_enabled']), open(AI, { shows: ['name="activity_steam_enabled" checked', 'name="meals_auto_vision" >'] }), auto([]), auto([...FLAGS]),
  models({ dig: ['codex', 'my <own>'], cloud_extract: ['claude', 'opus[1m]'] }, { dig: ['codex', ''] }), models({ summarize: ['gemini', 'gemini-2.5-pro'], plugin_llm: ['algorithm', 'sonnet'] }, { plugin_llm: ['algorithm', ''] }), models({ dig: ['claude', '知らない'] }, { dig: ['claude', ''] }),
  llm({ bins: { claude: 'claude', gemini: 'g e m', codex: 'codex' }, git_bash_path: 'C:\\日本 語\\bash.exe' }, save(AI, 'programs', { claude: ' ', gemini: ' g e m ', codex: 'codex', git_bash_path: ' C:\\日本 語\\bash.exe ' })),
  llm({ bins: { claude: '/nonexistent/claude', gemini: 'gemini', codex: 'codex' }, git_bash_path: '' }, save(AI, 'programs', { claude: '/nonexistent/claude' })),
];

const issued = (row) => ({ path: '/api/personality-export/status', rewrite: () => String(row) });
const personality = (enabled, screen) => both('PATCH', '/api/personality-export/settings', { enabled }, { path: `${API}/personality`, form: { enabled: enabled ? 'on' : '' }, ...screen });
const github = (token, user, screen) => both('POST', '/api/diary/settings', { github_user: user, github_token: token }, save(API, 'github', { github_user: ` ${user} `, github_token: token }, { hides: token ? [token] : [], ...screen }));
const checkGithub = (screen) => both('POST', '/api/diary/test-github', undefined, { path: `${API}/github/check`, form: press, ...screen });
const connections = [
  open(API, { shows: ['設定済み', '🐙 GitHub', '未設定', 'name="decimate_meters" value="0"', '渡せるようにする', 'name="show_polyline" checked'], hides: [...SECRETS, 'Legatus', '失効させる'] }),
  llm({ openai_model: 'gpt "x"' }, save(API, 'openai', { openai_model: ' gpt "x" ', openai_api_key: ' ' }, { shows: ['保存しました', 'value="gpt &quot;x&quot;"'] })), llm({ openai_model: '', openai_api_key: 'new-openai-key' }, save(API, 'openai', { openai_model: '', openai_api_key: 'new-openai-key' }, { hides: ['new-openai-key'] })),
  checkGithub({ shows: ['トークンがまだ保存されていません'] }), github('ghp_a', 'me & you'), checkGithub({ shows: ['me として使えます', 'scopes: repo, read:user', 'classic (5 文字)', 'user_public'] }), github('', 'u'), github('ghp_d', 'u'), checkGithub({ shows: ['使えません', 'status 401', '<ul class="probes">'] }),
  both('PATCH', '/api/tracks/settings', { decimate_meters: 12.5, show_polyline: false }, save(API, 'tracks', { decimate_meters: '12.5' })), both('PATCH', '/api/tracks/settings', { show_polyline: true }, save(API, 'tracks', { decimate_meters: '', show_polyline: 'on' }, { shows: ['value="12.5"'] })), open(`${API}/tracks`, { form: { decimate_meters: '1001' }, status: 400, shows: ['0〜1000 で入れてください'] }),
  both('PATCH', '/api/activity/settings', { steam_id: '76561198000000000' }, save(API, 'steam', { steam_id: ' 76561198000000000 ' })), both('PATCH', '/api/activity/settings', { steam_id: '', steam_api_key: 'new-steam-key' }, save(API, 'steam', { steam_id: '', steam_api_key: ' new-steam-key ' }, { hides: ['new-steam-key'] })),
  both('PATCH', '/api/maps/config', { apiKey: 'new-maps-key' }, save(API, 'maps', { apiKey: ' new-maps-key ' }, { hides: ['new-maps-key'] })), open(`${API}/maps`, { form: { apiKey: ' ' }, status: 400, shows: ['鍵を入力してください'] }),
  both('POST', '/api/maps/config/auto-fetch', undefined, { path: `${API}/maps/find`, form: press, from: API, shows: ['「地図」を保存しました (プロジェクト: parity-project)'], hides: ['key-of-'] }),
  personality(true, { shows: ['渡せるようにしました', 'トークンはまだありません'] }), both('POST', '/api/personality-export/token', undefined, { path: `${API}/personality/token`, form: press, shows: ['見えるのは、今だけです', '発行し直しますか？', '失効させる'] }), issued('発行した'), open(API, { shows: ['に発行、'], hides: ['見えるのは、今だけです'] }),
  both('DELETE', '/api/personality-export/token', undefined, { path: `${API}/personality/revoke`, form: press, shows: ['失効させました'] }), personality(false), both('POST', '/api/personality-export/token', undefined, { path: `${API}/personality/token`, form: press, status: 400, shows: ['id="failure"'] }),
];

const body = (sent, form) => llm({ user_profile: { age: null, sex: '', weight_kg: null, height_cm: null, activity_level: 'moderate', ...sent } }, save(PROFILE, 'body', { age: '', sex: '', weight_kg: '', height_cm: '', activity_level: 'moderate', ...form }));
const personal = [
  open(PROFILE, { shows: ['value="male" selected', 'メモ&lt;/textarea&gt;\n2 行目', 'value="moderate" selected', 'name="workplace_max_speed_kmh" value="5"'] }), body({ age: 30, sex: 'female', weight_kg: 52.5, height_cm: 160, activity_level: 'light' }, { age: '30', sex: 'female', weight_kg: '52.5', height_cm: '160', activity_level: 'light' }), body({}, { age: 'x' }), body({ sex: 'other', activity_level: 'x' }, { sex: 'other', activity_level: 'x' }),
  llm({ diary_global_memo: ' 1\n\n<b> ' }, save(PROFILE, 'memo', { diary_global_memo: ' 1\n\n<b> ' }, { shows: ['次の日記から使います', '\n 1\n\n&lt;b&gt; </textarea>'] })), llm({ diary_global_memo: '' }, save(PROFILE, 'memo', { diary_global_memo: '' })),
  privacy({ workplace_max_speed_kmh: 7.5 }, save(PROFILE, 'speed', { workplace_max_speed_kmh: '7.5' }, { shows: ['value="7.5"'] })), privacy({ workplace_max_speed_kmh: 999 }, save(PROFILE, 'speed', { workplace_max_speed_kmh: '999' }, { shows: ['value="200"'] })), privacy({}, save(PROFILE, 'speed', { workplace_max_speed_kmh: '' }, { shows: ['value="200"'] })),

  open(PRIVACY, { shows: ['軌跡を記録する', 'data-plain', 'id="desktop" hidden', 'name="tasks_reminder_hour" value="6"'], hides: ['Alexa', 'Legatus', 'Actio', 'MCP'] }),
  privacy({ tracks_enabled: true, tracks_visible: false, meals_enabled: false, meals_visible: false }, save(PRIVACY, 'records', { tracks_enabled: 'on' }, { hides: ['data-tab="meals"'] })), privacy({ tracks_enabled: true, tracks_visible: true, meals_enabled: true, meals_visible: true }, save(PRIVACY, 'records', { tracks_enabled: 'on', tracks_visible: 'on', meals_enabled: 'on', meals_visible: 'on' }, { shows: ['data-tab="meals"'] })),
  privacy({ workplace_geo_enabled: false, workplace_match_radius_m: 100 }, save(PRIVACY, 'workplace', { workplace_match_radius_m: '100' }, { hides: ['checkin.js'] })), privacy({ workplace_geo_enabled: true, workplace_match_radius_m: 1 }, save(PRIVACY, 'workplace', { workplace_geo_enabled: 'on', workplace_match_radius_m: '1' }, { shows: ['value="20"', 'checkin.js'] })),
  privacy({ tasks_reminder_enabled: false, tasks_reminder_nuntius_enabled: true, tasks_reminder_hour: 23, tasks_reminder_minute: 5, tasks_reminder_nuntius_url: 'https://n.test/?a=1&b="2"' }, save(PRIVACY, 'reminder', { tasks_reminder_nuntius_enabled: 'on', tasks_reminder_hour: '23', tasks_reminder_minute: '5', tasks_reminder_nuntius_url: ' https://n.test/?a=1&b="2" ' }, { shows: ['a=1&amp;b=&quot;2&quot;'] })),
];

const SWITCHES = ['captureMessage', 'capturePresence', 'captureVoice', 'captureReaction', 'aiProcess', 'mentionNotify', 'announce', 'autoTask', 'autoMemo', 'autoBookmark', 'autoMeal', 'autoRecommend'];
const discord = (on, texts, screen) => { const [sent, form] = flags(['enabled', ...SWITCHES], on); return both('PATCH', '/api/discord/config', { ...sent, selfUserId: '', guildId: '', ...texts }, save(DISCORD, '', { ...form, selfUserId: '', guildId: '', botToken: '', ...texts }, screen)); };
const bot = [
  open(DISCORD, { shows: ['Bot は切ってあります', '設定済み', 'name="autoMeal" checked', 'name="enabled" >'], hides: [...SECRETS, '通知トリガー'] }), discord(['enabled', 'autoTask'], { selfUserId: '1 "x"' }, { shows: ['使うサーバーの ID がありません', '1 &quot;x&quot;', 'name="autoMeal" >'] }), discord(SWITCHES, { guildId: '2', botToken: 'new-discord-token' }, { hides: ['new-discord-token'] }),
];

const put = (sent, screen) => both('PUT', '/api/home-presence', sent, screen);
const presence = (sent, form) => put({ config: { enabled: false, nearRadiusM: 0, hysteresisM: 0, staleMin: 0, cooldownMin: 0, ...sent } }, save(HOME, '', form));
const RULE_FORM = { id: '', name: '新しい "知らせ"', event: 'approach', message: ' 一言 ', categories: '', deadline: 'all', channel: 'announce' };
const CHANGED = { ...RULES[0], name: '直した', enabled: false, event: 'arrive', includeTasks: false, filter: { categories: ['a', 'b'], deadline: 'due_today_or_overdue' }, destinations: [{ kind: 'discord', channel: 'memo' }, { kind: 'line' }] };
const changedForm = { id: 'shop', name: '直した', event: 'arrive', message: '', categories: ' a, ,b ', deadline: 'due_today_or_overdue', channel: 'memo', discord: 'on', line: 'on' };
const ADDED = { id: '', name: '新しい "知らせ"', enabled: true, event: 'approach', message: ' 一言 ', includeTasks: false, filter: { categories: ['all'], deadline: 'all' }, sendWhenEmpty: false, destinations: [{ kind: 'line' }] };
const NOWHERE = { ...RULES[1], destinations: [] };
const lineSettings = (sent, form, screen) => both('PUT', '/api/line/settings', sent, save(HOME, 'line', form, screen));
const home = [
  open(HOME, { shows: ['自宅がまだ決まっていません', '買い物 &lt;b&gt;', '家を出た → LINE', '家に着いた → LINE・Discord #task', '&quot;一言&quot; &amp; &lt;i&gt;', 'value="&lt;分類&gt;"', 'value="買い物, 急ぎ"', 'トークンなし (止まっています)', '「買い物 &lt;b&gt;」を消しますか？'], hides: [...SECRETS, '新しい知らせ'] }), open(`${HOME}?add=1`, { shows: ['新しい知らせ', 'value="出発したら買い物"', '🚪'] }),
  presence({ enabled: true, nearRadiusM: 700, hysteresisM: 20, staleMin: 5, cooldownMin: 3 }, { enabled: 'on', nearRadiusM: '700', hysteresisM: '20', staleMin: '5', cooldownMin: '3' }), presence({}, { nearRadiusM: '', hysteresisM: 'x' }),
  put({ rules: [CHANGED, RULES[1]] }, { path: `${HOME}/rules/save`, form: changedForm, from: HOME, shows: ['知らせを保存しました', '家に着いた → LINE・Discord #memo'], hides: ['買い物 &lt;b&gt;'] }), open(`${HOME}/rules/save`, { form: { ...RULE_FORM, id: '無い' }, status: 400, shows: ['もうありません'] }),
  put({ rules: [RULES[1]] }, { path: `${HOME}/rules/remove`, form: { id: 'shop' }, from: HOME, shows: ['知らせを消しました'], hides: ['「直した」'] }), open(`${HOME}/rules/remove`, { form: { id: 'back', confirm: '「おかえり」を消しますか？' }, shows: ['「おかえり」を消しますか？'] }), open(`${HOME}/rules/remove`, { form: { id: 'shop' }, status: 400 }),
  put({ rules: [RULES[1], ADDED] }, { path: `${HOME}/rules/save`, form: { ...RULE_FORM, enabled: 'on', line: 'on' }, from: `${HOME}?add=1`, shows: ['新しい &quot;知らせ&quot;', '家の近くに来た → LINE'] }), put({ rules: [ADDED] }, { path: `${HOME}/rules/remove`, form: { id: 'back' }, shows: ['消しました'] }),
  put({ rules: [ADDED, { ...ADDED, name: '試す' }] }, { path: `${HOME}/rules/test`, form: { ...RULE_FORM, name: '試す', enabled: 'on', line: 'on' }, shows: ['送りました (LINE、タスク 0 件)', '試す'] }),
  put({ rules: [ADDED, { ...ADDED, name: '試す' }, { ...NOWHERE, id: '' }] }, { path: `${HOME}/rules/test`, form: { ...RULE_FORM, name: 'おかえり', event: 'arrive', message: RULES[1].message, deadline: 'due_today_or_overdue', sendWhenEmpty: 'on' }, shows: ['notice warning', '保存しましたが、送れませんでした: 送り先がありません', 'おかえり'] }),
  lineSettings({ token: '', to: `U${'1'.repeat(32)}` }, { token: '', to: `U${'1'.repeat(32)}` }), both('POST', '/api/line/test', {}, { path: `${HOME}/line/test`, form: press, shows: ['LINE に送りました'] }), lineSettings({ token: 'x', to: 'だめ' }, { token: 'x', to: 'だめ' }, { status: 400, shows: ['id="failure"', '送り先 ID は U / C / R で始まる'] }), lineSettings({ token: 'new-line-token', to: '' }, { token: 'new-line-token', to: '' }, { hides: ['new-line-token'] }),
  both('POST', '/api/line/test', {}, { path: `${HOME}/line/test`, form: press, status: 409 }), both('PUT', '/api/line/settings', { clearToken: true }, { path: `${HOME}/line/clear`, form: press, shows: ['LINE のトークンを消しました', '未設定'], hides: ['/line/clear'] }),
  both('POST', '/api/line/relay/token', {}, { path: `${HOME}/relay/token`, form: press, shows: ['見えるのは、今だけです', 'トークンあり'] }), open(HOME, { shows: ['トークンを作り直す'], hides: ['見えるのは、今だけです'] }), both('POST', '/api/line/relay/link-code', {}, { path: `${HOME}/relay/code`, form: press, shows: ['<pre>つなぐ ', 'まで、1 回だけ使えます'] }), both('DELETE', '/api/line/relay/token', undefined, { path: `${HOME}/relay/clear`, form: press, shows: ['トークンなし'] }),
];

const guide = [
  open(SETUP, { shows: ['Tailscale を使用した VPN', '&lt;tailscale-ip&gt;', 'side-list', '/ui/tutorial/restart'] }), open(`${SETUP}?open=packetmon`, { shows: ['start-monitor.ps1'] }), open(`${SETUP}?open=${encodeURIComponent('無い/')}`, { shows: ['この手引きはありません'] }), open(`${GUIDE}/invite`, { shows: ['案内を見る', 'role="dialog"'] }),
  both('POST', '/api/tutorial/complete', undefined, { path: `${GUIDE}/finish`, form: press, shows: ['いつでも見直せます'], status: 200 }), both('POST', '/api/tutorial/reset', undefined, { path: `${GUIDE}/restart`, form: press, shows: ['1 / 6', 'id="subscribe"', '通知の許可'] }), both('POST', '/api/tutorial/complete', undefined, { path: `${GUIDE}/finish`, form: press }),
  open(`${GUIDE}?step=0`, { shows: ['1 / 6'] }), open(`${GUIDE}?step=99`, { shows: ['6 / 6', '完了', 'class="feature"'] }), open(`${GUIDE}?step=x`, { shows: ['1 / 6'] }), open(`${GUIDE}?step=2`, { shows: ['name="diary_auto_generate" checked', '← 前へ', '次へ →'] }), open(`${GUIDE}?step=3`, { shows: ['http://localhost:', '拡張から届くのを待っています', 'data-refresh="5"'] }), open(`${GUIDE}?step=4`, { shows: ['ノートを開く'] }),
  privacy(flags(FLAGS, ['meals_auto_vision'])[0], { path: `${GUIDE}/auto`, form: { meals_auto_vision: 'on' }, shows: ['2 / 6', '保存しました', 'name="diary_auto_generate" >'] }), { method: 'POST', path: '/api/access', body: { url: 'https://seen.test/' }, rewrite: () => '' }, open(`${GUIDE}?step=3`, { shows: ['拡張とつながっています'], hides: ['data-refresh="5"'] }),
  open(`${GUIDE}?step=5`, { shows: ['合言葉なし', 'id="maps-key"', '設定済み'], hides: SECRETS }), both('POST', '/api/locations/settings/regenerate', undefined, { path: `${GUIDE}/key`, form: press, shows: ['5 / 6', '見えるのは、今だけです', '合言葉を作り直す'] }), open(`${GUIDE}?step=5`, { shows: ['合言葉あり'], hides: ['見えるのは、今だけです'] }),
  both('PATCH', '/api/maps/config', { apiKey: 'guide-key' }, { path: `${API}/maps`, form: { apiKey: 'guide-key' }, from: `${GUIDE}?step=5`, shows: ['5 / 6', '地図の鍵を保存しました'], hides: ['guide-key'] }),
];

const UUID = /[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}/g;
const RANDOM = ['features.line_relay.token_hash', 'locations.ingest_key', 'personality_share.'];
/** 乱数でできる鍵と番号だけを伏せる */
export function fixRow(table, row) {
  if (table.startsWith('line_relay_')) return Object.fromEntries(Object.entries(row).map(([key, value]) => [key, typeof value]));
  if (table === 'app_http_errors' && row.path.startsWith('/api/home-presence/rules/')) return null;		// 番号が乱数なので、Node 版には試し送りを送っていない
  if (table !== 'app_settings') return withoutScreens(table, row);
  return { ...row, value: RANDOM.some((key) => row.key.startsWith(key)) ? typeof row.value : row.value.replace(UUID, '<uuid>') };
}

export async function setup(context) {
  const [line, github] = [await startLine(), await startGithub(context)];
  return {
    requests: [...ai, ...connections, ...personal, ...bot, ...home, ...guide], seed, fixRow, stop: async () => { await line.stop(); await github.stop(); }, check: github.check,
    env: { ...line.env, ...github.env, PATH: `${fileURLToPath(new URL('../fixtures/bin', import.meta.url))}:${process.env.PATH}`, FAKE_GCLOUD: 'usual' },
  };
}

const failing = (scene, text) => ({ name: `gcloud-${scene}`, env: { PATH: `${fileURLToPath(new URL('../fixtures/bin', import.meta.url))}:${process.env.PATH}`, FAKE_GCLOUD: scene }, requests: [both('POST', '/api/maps/config/auto-fetch', undefined, { path: `${API}/maps/find`, form: press, status: 502, shows: [text] })] });
export const variants = [failing('broken', 'gcloud が見つかりません'), failing('no-project', 'gcloud config set project'), { name: 'empty', seed: () => {}, requests: [open(HOME, { shows: ['まだ知らせはありません'] }), open(AI), open(API)] }];
