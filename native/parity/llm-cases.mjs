import { bookSamples } from './book-samples.mjs';
import { checkSamples } from './check-samples.mjs';
import { catalogGroup } from './catalog-cases.mjs';
import { htmlSamples } from './html-samples.mjs';
import { packetSamples } from './packet-samples.mjs';
import { pageSamples } from './page-samples.mjs';
import { patternSamples } from './pattern-samples.mjs';
import { homeWalks, railPages } from './rail-and-home-samples.mjs';
import { photoSamples } from './photo-samples.mjs';
import { formSamples, shopSamples } from './shop-samples.mjs';

// llm.mjs が両方に頼む仕事。設定の中の <api> は偽の API の番地、<work> は作業用のディレクトリに置き換わる
const roles = { LUDIARS_MODEL_ROLES_FILE: '<work>/roles.json' };
const as = (provider, task = 'dig', more = {}) => ({ [`llm.${task}.provider`]: provider, ...more });
const behave = (orders, rest = '') => `${JSON.stringify(orders)}\n${rest}`;
const codexLines = [
  'startup log', '{"message":{"role":"assistant","content":"first"}}', '{"message":{"role":"user","content":"not a response"}}',
  '{"payload":{"message":{"role":"assistant","content":[{"text":"最後の"},5,{"type":"x"},{"text":"返事"}]}}}', '  ', '{"type":"turn.completed"}', '',
].join('\r\n');
const gamma = (scene, more = {}) => as('gamma', 'dig', { 'llm.gamma.base_url': `<api>/${scene}/v1/`, ...more });

export const groups = [
  {
    name: 'cli',
    env: { ...roles, ANTHROPIC_API_KEY: 'dummy', openai_api_key: 'dummy', LICTOR_SESSION: 'x', CLAUDECODE: '1', KEPT: '日本 語', CLAUDE_CODE_GIT_BASH_PATH: '/env/bash' },
    runs: [
      { task: 'dig', prompt: '既定で頼む' },
      { task: 'diary_highlights', prompt: '既定のモデルが違う仕事' },
      { task: 'rss_score', prompt: 'haiku', tools: [] },
      { task: 'dig', prompt: '道具つき', tools: ['WebSearch', 'WebFetch(domain:example.com)'] },
      { task: 'dig', prompt: '', note: '空の依頼文' },
      { task: 'dig', prompt: `長い依頼文 ${'あ"\\\n'.repeat(200_000)}`, note: '長い依頼文' },
      { task: 'dig', prompt: 'モデルを名指し', settings: { 'llm.dig.model': 'claude-pinned-1[1m]', 'runtime.git_bash_path': '/set/bash' } },
      { task: 'dig', prompt: '別の Claude でないモデル', settings: { 'llm.dig.model': 'gpt-x' } },
      { task: 'dig', prompt: 'おかしなモデル', settings: { 'llm.dig.model': 'claude-x; rm' } },
      { task: 'dig', prompt: '表に無い役割', settings: { 'llm.dig.model': 'fable' } },
      { task: 'dig', prompt: behave({ stdout: codexLines }), settings: as('codex') },
      { task: 'dig', prompt: behave({ stdout: '{"text":""}\n[1]\nnull\n"x"\n' }), tools: [], settings: as('codex', 'dig', { 'llm.dig.model': 'luna[400k]' }) },
      { task: 'dig', prompt: 'codex の名指し', tools: ['x'], settings: as('codex', 'dig', { 'llm.dig.model': 'codex-mini-latest' }) },
      { task: 'dig', prompt: 'codex に Claude のモデル', settings: as('codex', 'dig', { 'llm.dig.model': 'opus' }) },
      { task: 'dig', prompt: 'gemini へ', tools: [], settings: as('gemini') },
      { task: 'meal_vision', prompt: 'gemini の名指し', settings: as('gemini', 'meal_vision', { 'llm.meal_vision.model': 'gemini-2.5-pro' }) },
      { task: 'dig', prompt: 'AI を使わない', settings: as('algorithm') },
      { task: 'dig', prompt: '知らない相手', settings: as('nobody') },
      { task: 'dig', prompt: behave({ exit: 3, stderr: `だめ😀${'え'.repeat(500)}`, stdout: '途中' }), note: '失敗' },
      { task: 'dig', prompt: behave({ exit: 1, stderr: '' }), settings: as('gemini'), note: '黙って失敗' },
      { task: 'dig', prompt: behave({ kill: 'SIGTERM' }), note: 'シグナルで終わる' },
      { task: 'dig', prompt: behave({ sleepMs: 60_000 }), timeoutMs: 1500, note: '時間切れ' },
      { task: 'dig', prompt: '見つからない CLI', settings: { 'llm.bin.claude': 'no-such-cli' } },
      { task: 'dig', prompt: '見つからない gemini', settings: as('gemini', 'dig', { 'llm.bin.gemini': '/no/such' }) },
    ],
  },
  {
    name: 'cli/no-role-map',
    env: { LUDIARS_ONESHOT_MODEL_LUNA: 'gpt-from-env' },
    runs: [
      { task: 'diary_weekly', prompt: 'CLI の別名のまま渡る' },
      { task: 'dig', prompt: '表が無いと決められない', settings: as('codex') },
      { task: 'dig', prompt: '環境変数で決める', settings: as('codex', 'dig', { 'llm.dig.model': 'luna' }) },
    ],
  },
  {
    name: 'api',
    env: roles,
    runs: [
      { task: 'dig', prompt: '手元の LLM へ "引用" と\n改行', settings: gamma('ok') },
      { task: 'dig', prompt: '鍵とモデルつき', settings: gamma('ok', { 'llm.gamma.api_key': 'dummy-gamma', 'llm.gamma.model': 'qwen', 'llm.dig.model': '' }) },
      { task: 'dig', prompt: '仕事ごとのモデル', settings: gamma('ok', { 'llm.gamma.model': 'qwen', 'llm.dig.model': 'mine' }) },
      { task: 'dig', prompt: '空の返事', settings: gamma('empty') },
      { task: 'dig', prompt: 'null の返事', settings: gamma('null-content') },
      { task: 'dig', prompt: '頭の印', settings: gamma('bom') },
      { task: 'dig', prompt: '失敗', settings: gamma('fails') },
      { task: 'dig', prompt: '時間切れ', timeoutMs: 300, settings: gamma('hangs'), intended: () => ({ error: 'Gamma: timeout' }) },
      { task: 'dig', prompt: 'OpenAI へ', settings: as('openai', 'dig', { 'llm.openai.api_key': 'dummy-openai', 'llm.openai.model': 'gpt-y' }) },
      { task: 'dig', prompt: 'モデルが無い', settings: as('openai', 'dig', { 'llm.openai.api_key': 'dummy-openai', 'llm.openai.model': ' ' }) },
      { task: 'dig', prompt: '鍵が無ければ Claude へ', settings: as('openai') },
    ],
  },
  {
    name: 'summary',
    env: { ...roles, MEMORIA_SUMMARY_CLAUDE_TOKEN: 'dummy-claude', MEMORIA_SUMMARY_API_KEY: 'dummy-api', MEMORIA_ADMIN_TOKEN: 'dummy-admin', ANTHROPIC_API_KEY: 'dummy' },
    runs: [
      { task: 'summarize', prompt: '要約を Claude へ' },
      { task: 'summarize', prompt: behave({ exit: 2, stderr: '秘密かもしれない' }), settings: { 'llm.summarize.model': 'claude-pinned' }, note: '失敗の理由は出さない' },
      { task: 'summarize', prompt: behave({ fill: 1024 * 1024 + 1 }), note: '出しすぎ' },
      { task: 'summarize', prompt: 'x'.repeat(40_001), note: '長すぎる依頼文' },
      { task: 'summarize', prompt: 'codex には頼めない', settings: as('codex', 'summarize') },
      ...['ok', 'fails', 'tools', 'blank', 'huge'].map((scene) => ({
        task: 'summarize', prompt: scene, note: `手元の LLM (${scene})`, settings: as('gamma', 'summarize', { 'llm.gamma.base_url': `<api>/${scene}/v1` }),
        ...scene === 'huge' && { intended: () => ({ error: 'response too large' }) },
      })),
      { task: 'summarize', prompt: '1 分で 10 個目' },
      { task: 'summarize', prompt: '11 個目は断る' },
    ],
  },
  {
    name: 'summary/no-credentials',
    runs: [
      { task: 'summarize', prompt: '鍵が無い' },
      { task: 'summarize', prompt: 'OpenAI の鍵が無い', settings: as('openai', 'summarize', { 'llm.openai.model': 'gpt-y' }) },
      { task: 'summarize', prompt: 'モデルが無い', settings: as('openai', 'summarize') },
      { task: 'summarize', prompt: '手元の LLM は鍵が要らない', settings: as('gamma', 'summarize', { 'llm.gamma.base_url': '<api>/ok/v1', 'llm.gamma.model': 'mine' }) },
      { task: 'summarize', prompt: '認証つきの番地', settings: as('gamma', 'summarize', { 'llm.gamma.base_url': 'http://u:p@127.0.0.1:1/v1' }) },
    ],
  },
  {
    name: 'forward',
    env: { ...roles, MEMORIA_CONCORDIA_FORWARD: '1', MEMORIA_CONCORDIA_URL: '<api>//' },
    runs: [
      { task: 'dig', prompt: `長い依頼文 ${'あ'.repeat(5000)}` },
      { task: 'article_write', prompt: behave({ exit: 1, stderr: 'だめ' }) },
      { task: 'dig', prompt: 'モデルの無い相手は流さない', settings: as('codex', 'dig', { 'llm.dig.model': 'astra' }) },
    ],
  },
  {
    name: 'queue',
    runs: [],
    queue: {
      historyLimit: 3,
      jobs: [
        { meta: { kind: 'summary', bookmarkId: 1, title: '一つ目', url: '' } },
        { meta: { kind: 'dig', title: '失敗する', status: 'うその状態' }, error: 'だめでした' },
        { meta: {} },
        { meta: { seq: 99, kind: null, nested: { a: [1, null] } } },
      ],
    },
  },
  { name: 'page-text', runs: [], texts: htmlSamples },
  { name: 'photo-meta', env: { TZ: 'Asia/Tokyo' }, runs: [], photos: photoSamples },
  { name: 'photo-meta/summer-time', env: { TZ: 'America/New_York' }, runs: [], photos: photoSamples.slice(0, 400) },
  { name: 'shopping', runs: [], shops: shopSamples, forms: formSamples },
  { name: 'books', runs: [], books: bookSamples },
  { name: 'saved-pages', runs: [], savedPages: pageSamples },
  { name: 'patterns', runs: [], patterns: patternSamples },
  { name: 'rail-and-home', runs: [], rails: railPages, walks: homeWalks },
  { name: 'packets', runs: [], packets: packetSamples },
  { name: 'outbound-check', runs: [], checks: checkSamples },
  catalogGroup,
];
for (const group of groups) for (const run of group.runs) run.settings ??= {};
