// Discord の設定の口と、Bot が動いていないときの投稿の口。タスクの通知 (/api/discord/notify-triggers) は移していない
import { refusedAs } from '../lib/compare.mjs';
import { saveSettings } from '../lib/fake-llm-api.mjs';

const config = { path: '/api/discord/config' };
const patch = (body, note) => ({ method: 'PATCH', path: '/api/discord/config', body, note });
const post = (path, body) => ({ method: 'POST', path, body });
const SWITCHES = ['enabled', 'captureMessage', 'capturePresence', 'captureVoice', 'captureReaction', 'aiProcess', 'mentionNotify', 'announce', 'autoTask', 'autoMemo', 'autoBookmark', 'autoMeal', 'autoRecommend'];
const all = (value) => Object.fromEntries(SWITCHES.map((name) => [name, value]));
const TEXTS = ['selfUserId', 'guildId', 'newsTime', 'recommendTime'];
const texts = (value) => Object.fromEntries(TEXTS.map((name) => [name, value]));

const withError = ({ ok, reason }) => ({ ok, error: reason, reason });
const POSTS = [...[{}, { text: '' }, { text: ' \u3000' }, { text: null }, '{', '[]'].map((body) => post('/api/discord/announce', body)), post('/api/discord/announce'),
  // 投稿できなかったときは、C++ 版だけがそう答える
  ...[{ text: 5 }, { text: '知らせ' }].map((body) => refusedAs(409, post('/api/discord/announce', body))),
  ...[undefined, {}].map((body) => ({ ...post('/api/discord/recommend/post-now', body), intended: withError })), post('/api/rss/discord-post')];
const EDITS = [
  config, patch({}), patch('{'), patch('[]'), patch({ unknown: 1, monitor: false, news: false, briefing: false }, '画面に無い項目'), patch(all(false)), patch(all(1)), patch(all('')), patch(all('0')), patch(all(null)), patch(all([])), patch({ enabled: true }),
  patch(texts(' 12:34 ')), patch(texts(5)), patch(texts(null)), patch({ guildId: '' }), patch({ botToken: ' ' }), patch({ botToken: 5 }), config, patch({ botToken: ' dummy-token ' }), config, patch({ guildId: '1', selfUserId: '2' }), config, patch({ selfUserId: '' }), config, patch({ enabled: false }), config,
  { ...config, method: 'PUT', body: {} }, { ...patch({}), headers: { origin: 'https://evil.example' } }, { ...config, headers: { host: 'evil.example' } },
];

export const requests = [...POSTS, ...EDITS];
export const variants = [
  { name: 'saved', requests: [config], seed: (db) => saveSettings(db, { 'features.discord.enabled': 'off', 'features.discord.capture.message': 'no', 'features.discord.capture.voice': 'x', 'features.discord.announce': '', 'features.discord.monitor': 'false', 'features.discord.news': '0', 'features.discord.self_user_id': '42', 'features.discord.bot_token': '' }) },
  { name: 'env-token', env: { MEMORIA_DISCORD_BOT_TOKEN: 'dummy-token' }, requests: [config, ...POSTS.slice(-2)], seed: (db) => saveSettings(db, { 'features.discord.enabled': '1', 'features.discord.self_user_id': '42' }) },
];
