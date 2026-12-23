// LLM の設定・待ち行列の様子・gcloud からの地図の鍵。CLI や API に届くものは native/parity/llm.mjs で比べる
import { fileURLToPath } from 'node:url';

const fakeBin = fileURLToPath(new URL('../fixtures/bin', import.meta.url));
const withGcloud = (scene) => ({ PATH: `${fakeBin}:/usr/bin:/bin`, FAKE_GCLOUD: scene });

export const env = {
  ...withGcloud('ok'), CLAUDE_CODE_GIT_BASH_PATH: 'C:/env/bash.exe',
  MEMORIA_ADMIN_TOKEN: 'parity-admin', MEMORIA_BOOKMARK_TOKEN: 'parity-bookmark',
};

const read = (extra = {}) => ({ path: '/api/llm/config', mask: ['runtime'], ...extra });
const patch = (body, extra = {}) => ({ method: 'PATCH', path: '/api/llm/config', body, ...extra });

export function seed(db) {
  db.exec(`
    INSERT INTO app_settings (key, value) VALUES ('llm.dig.provider', 'gamma'), ('llm.dig.model', 'qwen'), ('llm.rss_score.provider', ''),
      ('llm.gamma.api_key', 'dummy-gamma-key'), ('user.age', 'abc'), ('user.weight_kg', ' 60.50 ');
  `);
}

export const requests = [
  read(),
  patch({
    tasks: { summarize: { provider: 'openai', model: 'gpt-x' }, dig: { model: '' }, diary_work: { provider: null }, 未知: { provider: 5, model: true }, ai_advice: null, task_review: 'x', plugin_llm: {} },
    bins: { claude: '/opt/claude 日本', codex: '', other: 'x', gemini: null },
    openai_api_key: 'dummy-openai-key', openai_model: 'gpt-y', gamma_base_url: 'http://127.0.0.1:1/v1//', gamma_api_key: '***', gamma_model: 7, git_bash_path: 'C:/set/bash.exe',
    diary_global_memo: '覚え書き\n2 行目',
    user_profile: { age: 41, sex: 'male', weight_kg: 61.25, height_cm: null, activity_level: 'very_active' },
  }),
  read(),
  patch({ openai_api_key: '***', user_profile: { age: 'x', sex: 'other', weight_kg: '1', height_cm: 1e999, activity_level: 'lazy' } }, { note: '伏せた鍵と受けない値' }),
  patch('{"user_profile":{"age":1e999,"height_cm":170.0,"weight_kg":1e21}}', { headers: { 'content-type': 'application/json;charset=utf-8' }, note: '大きすぎる数' }),
  read(),
  patch({ user_profile: [], diary_global_memo: 5, tasks: null, bins: 3, gamma_api_key: null, openai_api_key: '' }),
  read(),
  patch({ user_profile: 'x', diary_global_memo: '' }),
  patch('壊れた本文', { headers: { 'content-type': 'APPLICATION/JSON' } }),
  patch('{}', { note: '本文の型が無い' }),
  patch('{}', { headers: { 'content-type': 'application/jsonp' } }),
  patch('{}', { headers: { 'content-type': 'text/plain' } }),
  read({ headers: { origin: 'null' }, mask: [] }),
  read({ headers: { origin: 'https://evil.example' }, mask: [] }),
  read({ headers: { origin: 'chrome-extension://abc' }, mask: [] }),
  // 中継を通った公開用の名前からは、管理の鍵が要る
  read({ headers: { host: 'memoria.ai-run-do.com' }, mask: [] }),
  read({ headers: { host: 'memoria.ai-run-do.com', 'x-memoria-admin-token': 'wrong' }, mask: [] }),
  read({ headers: { host: 'memoria.ai-run-do.com', 'x-memoria-bookmark-token': 'parity-bookmark' }, mask: [] }),
  read({ headers: { host: 'memoria.ai-run-do.com', 'x-memoria-admin-token': 'parity-admin' } }),
  read({ headers: { host: 'memoria.ai-run-do.com', origin: 'https://memoria.ai-run-do.com', 'x-forwarded-proto': 'https', 'x-memoria-admin-token': 'parity-admin' } }),
  read({ headers: { host: 'memoria.ai-run-do.com', origin: 'https://memoria.ai-run-do.com' }, mask: [], note: '名前は合うが鍵が無い' }),

  { path: '/api/queue' },
  { path: '/api/queue/items' },

  { method: 'POST', path: '/api/maps/config/auto-fetch' },
  { path: '/api/maps/config' },
];

const scenes = ['broken', 'no-account', 'no-project', 'list-fails', 'list-fails-silently', 'no-keys', 'not-json', 'nameless', 'unrestricted', 'only-other', 'no-string'];
export const variants = [
  ...scenes.map((scene) => ({ name: `gcloud-${scene}`, env: withGcloud(scene), requests: [{ method: 'POST', path: '/api/maps/config/auto-fetch' }] })),
  { name: 'no-gcloud', env: { PATH: '/nonexistent' }, requests: [{ method: 'POST', path: '/api/maps/config/auto-fetch' }] },
  // 2 つの鍵が同じ値なら、どちらも使えない
  { name: 'same-tokens', env: { MEMORIA_ADMIN_TOKEN: 'same', MEMORIA_BOOKMARK_TOKEN: 'same' }, requests: [read({ headers: { host: 'memoria.ai-run-do.com', 'x-memoria-admin-token': 'same' }, mask: [] }), read()] },
];
