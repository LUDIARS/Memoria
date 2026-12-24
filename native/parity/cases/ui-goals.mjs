// 画面: 今月の目標 (公開の目標・ロードマップ・Actio にある個別の目標)
import { mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';

import { actioTask, startActioPair } from '../lib/fake-actio.mjs';

export { fixRow } from '../lib/screens.mjs';

const HOME = '/ui/goals';
const member = (repo, more = {}) => ({ repo, role: '役目 & <役>', importance: 3, status: 'active', completion: 40, mediumTermTarget: 80, ...more });
const goal = (text, done, metric) => ({ text, done, ...metric && { metric } });
const month = (name, more = {}) => ({ month: name, theme: `テーマ <${name}>`, created: 'x', achievement: null, evaluated: null, goals: [], ...more });
const line = (code, more = {}) => ({ id: code, code, title: `事業 <${code}>`, subtitle: '副題', icon: '🎮', accent: '#ff8800', visibility: 'private', summary: 's', status: '現状 & 今', updated: 'x', ...more });

/** ロードマップのリポの並び。壊れたものも 1 つ */
export function writeRoadmaps(root) {
  const write = (repo, files) => {
    mkdirSync(join(root, repo, 'data'), { recursive: true });
    for (const [name, value] of Object.entries(files)) writeFileSync(join(root, repo, 'data', name), typeof value === 'string' ? value : JSON.stringify(value));
  };
  write('roadmap-a', {
    'services.json': { line: line('A'), members: [member('Repo<1>'), member('Repo2', { importance: 1, completion: null, mediumTermTarget: 120, statusLabel: '休止 <中>' }), member('Repo3', { importance: 2 })] },
    'roadmap.json': { months: [month('2026-03', { achievement: 85, goals: [goal('できた <目標>', true, '計測 & 値'), goal('だめだった', false), goal('まだ', null)] }), month('2026-02', { achievement: 30, goals: [goal('先月', true)] })] },
    'contract.json': { grade: 'B', summary: { violations: 3, skipped: 0 }, global: { grade: 'A', violations: 0 }, generated: '2026-03-01' },
  });
  write('roadmap-b', { 'services.json': { line: line('B', { accent: 'red" onload="x' }), members: [] }, 'roadmap.json': { months: [] } });
  write('roadmap-broken', { 'services.json': '{oops', 'roadmap.json': '{}' });
  mkdirSync(join(root, 'LUDIARS', 'docs', 'data'), { recursive: true });
  writeFileSync(join(root, 'LUDIARS', 'docs', 'data', 'services.json'), JSON.stringify({ roadmaps: [
    { id: 'p', title: '公開 <目標>', accent: '#0af', summary: '概要 & 説明', visibility: 'public', members: [{ repo: 'Open<1>', mediumTermTarget: 70 }] }, { id: 'q', title: '隠すもの', accent: '#000', summary: 'x', visibility: 'private', members: [] },
  ] }));
}

const seed = (db) => db.exec("INSERT INTO goal_eval_logs (goal_id, date, status, evaluated_at) VALUES (3, '2026-03-01', 'todo', 'x'), (3, '2026-03-02', 'doing', 'x'), (3, '2026-03-12', 'done', 'x'), (3, '2026-02-01', 'done', 'x')");
const own = (n, more) => actioTask(`own-${n}`, { kind: 'goal', pluginId: 'memoria', pluginRef: `memoria:${n}`, pluginPayload: { memoria: { created_at: '2026-01-01 00:00:00' } }, ...more });
const TASKS = [own(3, { title: '個別 <目標>', status: 'in_progress', description: '説明 & 1\n2 行目', deadline: '2026-03-31T09:00' }), own(4, { title: '済んだ目標', status: 'done' }), actioTask('task', { title: '目標でないタスク' })];

const open = (path, more = {}) => ({ screen: { path, ...more } });
const both = (method, path, body, screen, note) => ({ method, path, body, screen, note });
const askActio = { path: '/api/tasks?kind=goal&limit=200' };
const own_page = (month_name, more) => ({ ...both('GET', askActio.path, undefined, { path: `${HOME}/own?month=${month_name}`, ...more }) });

async function setupWith({ write, tasks, requests, actio = {} }) {
  const root = mkdtempSync(join(tmpdir(), 'memoria-roadmaps-'));
  write?.(root);
  const pair = await startActioPair({ tasks, ...actio }, { LUDIARS_ROOT: root, ACTIO_TOKEN: 'actio-parity-token' });
  return { ...pair, seed, requests, stop: async () => { await pair.stop(); rmSync(root, { recursive: true, force: true }); } };
}

export const setup = () => setupWith({ write: writeRoadmaps, tasks: TASKS, requests: [
  open(`${HOME}?month=2026-03`, { shows: [
    '公開 &lt;目標&gt;', '概要 &amp; 説明', 'Open&lt;1&gt;', '中期目標 70%', 'fill="#0af"', 'fill="#ff8800"', 'fill="gray"', '2 事業ライン ・ 1/3 達成', '読めなかったもの: roadmap-broken', '<option value="2026-03" selected>2026年3月', '<option value="2026-02" >2026年2月',
    '事業 &lt;A&gt;', '参考成熟度 40%', '連結 B', '違反 3 件・2026-03-01', 'テーマ &lt;2026-03&gt;', '達成率 85%', '目標 1/3', 'できた &lt;目標&gt;', '計測 &amp; 値', 'class="missed"', '構成リポ 3 (うち中核 1)', '現状 &amp; 今', 'Repo&lt;1&gt;', '★★★', '★☆☆', '★★☆', '中期 80%', '休止 &lt;中&gt;', '役目 &amp; &lt;役&gt;',
    '計画未作成', '参考成熟度 —', 'この月の目標は未設定です', `data-load="${HOME}/own?month=2026-03"`, 'href="/ui/goals?month=2026-03"',
  ], hides: ['隠すもの', 'onload="x', '120%', '月末評価待ち'] }),
  open(`${HOME}?month=2025-01`, { shows: ['<option value="2025-01" selected>2025年1月', '計画未作成'] }), open(HOME, { shows: ['data-load="/ui/goals/own?month=20'] }),
  both('GET', '/api/roadmaps?month=2026-3', undefined, { path: `${HOME}?month=2026-3`, shows: ['ロードマップを読めません: month must be YYYY-MM', '公開 &lt;目標&gt;'] }),
  own_page('2026-03', { shows: ['個別 &lt;目標&gt;', '🔄 進行中', '期限: 2026-03-31', '説明 &amp; 1\n2 行目', 'title="2026-03-02 進行中">2<', 'title="2026-03-12 達成">12<', '✅ 達成', 'まだ評価の記録はありません', '2026年3月 ・ 2 件'], hides: ['目標でないタスク', '2026-02-01'] }),
  // 個別の目標の画面は、目標のほかに評価も読む。Node 版にも同じ順で読ませる
  both('GET', '/api/goal-evals?month=2026-03', undefined, { path: `${HOME}?month=2026-02`, shows: ['達成率 30%', '先月', '1/1 達成'] }),
] });

export const variants = [
  { name: 'nothing', setup: () => setupWith({ tasks: [], requests: [
    both('GET', '/api/public-goals', undefined, { path: HOME, shows: ['公開目標を読み込めません', 'ロードマップ (roadmap-* リポ) がまだありません'] }), own_page('2026-03', { shows: ['<div id="own-goals"></div>'], hides: ['個別の目標'] }),
  ] }) },
  { name: 'actio-down', setup: () => setupWith({ write: writeRoadmaps, tasks: [], actio: { answer: () => [500, { error: '<落ちた>' }] }, requests: [own_page('2026-03', { shows: ['読めません: '], hides: ['<落ちた>'] })] }) },
];
