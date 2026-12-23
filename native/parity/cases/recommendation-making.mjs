// おすすめを作る中身: 材料の集め方と 8 人への依頼、まとめの依頼、返事の読み方。返事は材料の文に書いた印で決める
import { ECHO_CLAUDE, NO_CLAUDE, replyMark, saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';

const DAY_MS = 86_400_000;
const sqlTime = (daysBack) => new Date(Date.now() - daysBack * DAY_MS).toISOString().slice(0, 19).replace('T', ' ');
const isoTime = (daysBack) => new Date(Date.now() - daysBack * DAY_MS).toISOString();
const SPACES = '途中の\n\n 改行\t\u3000と空白 ';

function materials(db, synthesis) {
  const insert = (table, rows) => {
    for (const row of rows) db.prepare(`INSERT INTO ${table} (${Object.keys(row).join(', ')}) VALUES (${Object.keys(row).map(() => '?').join(', ')})`).run(...Object.values(row));
  };
  const visit = (domain, title, daysBack) => ({ url: `https://${domain ?? 'x'}/`, domain, title, visited_at: sqlTime(daysBack) });
  insert('visit_events', [
    visit('a.test', '一つ目', 1), visit('a.test', '一つ目', 2), visit('a.test', '二つ目', 0.5), visit('a.test', '', 1), visit('a.test', null, 1), visit('a.test', '三つ目', 3), visit('a.test', '四つ目', 4), visit('a.test', '古い', 9),
    visit('b.test', '長い題名'.repeat(60), 1), visit('', 'x', 1), visit(null, 'x', 1), visit('old.test', 'x', 8), ...Array.from({ length: 32 }, (_, index) => visit(`many${index}.test`, `題 ${index}`, 5)), visit('c.test', replyMark('ブラウザの分析'), 1), visit('c.test', null, 1),
  ]);
  const bookmark = (id, daysBack, more = {}) => ({ id, url: `https://b.test/${id}`, title: `題名 ${id}`, html_path: 'x', status: 'done', created_at: sqlTime(daysBack), ...more });
  insert('bookmarks', [
    bookmark(1, 1, { summary: '要'.repeat(300), memo: 'め'.repeat(100) }), bookmark(2, 2, { title: `印 ${replyMark(`分析です ${replyMark(synthesis)} ${'長'.repeat(6000)}`)}` }), bookmark(3, 8), ...Array.from({ length: 45 }, (_, index) => bookmark(10 + index, 3 + index / 100)),
  ]);
  insert('bookmark_categories', [[1, '技術'], [1, 'あ'], [2, 'x'], [12, 'y'], [3, '古い']].map(([bookmark_id, category]) => ({ bookmark_id, category })));
  const event = (kind, source, content, daysBack) => ({ kind, source, content, occurred_at: sqlTime(daysBack) });
  insert('activity_events', [
    event('git_commit', 'repo-a', `直し\n\n${'本文'.repeat(50)}`, 1), event('git_commit', null, 'c'.repeat(300), 2), event('git_commit', 'repo-b', '', 3), event('git_commit', 'repo-a', 'もう一つ', 4), event('git_commit', 'old', 'x', 10),
    ...Array.from({ length: 90 }, (_, index) => event('git_commit', `repo-${index % 20}`, `変更 ${index}`, 5 + index / 1000)),
    event('claude_code_prompt', null, SPACES.repeat(60), 1), event('claude_code_prompt', 'repo-a', '頼む', 2), event('other', 'x', 'x', 1),
  ]);
  const game = (appid, name, minutes, daysBack) => ({ appid, name, playtime_2weeks_min: minutes, sampled_at: sqlTime(daysBack) });
  insert('steam_activity', [game(1, 'ゲーム', 10, 3), game(1, 'ゲーム', 95, 1), game(2, '遊んでいない', 5, 3), game(2, '遊んでいない', 5, 1), game(3, '少し', 0, 2), game(3, '少し', 1, 1), game(4, 'null', null, 1)]);
  const app = (process_name, window_title, seconds, daysBack = 1) => ({ process_name, window_title, sample_interval_sec: seconds, sampled_at: sqlTime(daysBack) });
  insert('app_samples', [app('code.exe', 'a.cpp', 630), app('code.exe', 'b.cpp', 300, 2), app('code.exe', 'a.cpp', 30, 3), app('code.exe', 'c.cpp', 30, 4), app('code.exe', 'd.cpp', 30, 5), app('code.exe', '', 30), app('short.exe', 'x', 299), app('just.exe', null, 300), app('half.exe', 'y'.repeat(300), 330)]);
  insert('applications', [{ process_name: 'code.exe', name: 'コード', kind: 'work' }, { process_name: 'just.exe', name: null, kind: null }]);
  insert('dig_sessions', [
    { query: '調べた', status: 'done', result_json: `{"summary":"${'概観\\n'.repeat(200)}"}`, created_at: sqlTime(1) }, { query: '途中', status: 'pending', result_json: null, created_at: sqlTime(2) }, { query: '空白', status: 'done', result_json: SPACES.repeat(80), created_at: sqlTime(3) }, { query: '古い', status: 'done', result_json: '{}', created_at: sqlTime(8) },
  ]);
  insert('rss_feeds', [{ id: 1, url: 'https://feed.test/', title: 'フィード' }, { id: 2, url: 'https://feed2.test/', title: null }]);
  const article = (guid, daysBack, more = {}) => ({ feed_id: 1, guid, url: `https://news.test/${guid}`, title: `記事 ${guid}`, published_at: daysBack === null ? null : isoTime(daysBack), fetched_at: isoTime(0.1), ai_status: 'done', ...more });
  insert('rss_articles', [
    article('a', 1, { ai_score: 5, summary: '元の概要' }), article('b', 2, { ai_score: 9, ai_summary: SPACES.repeat(30), feed_id: 2 }), article('c', 0.5), article('d', null, { ai_score: 1, ai_summary: '', summary: 'AI の概要が空' }), article('e', 4, { ai_score: 10 }),
    ...Array.from({ length: 35 }, (_, index) => article(`many${index}`, 1 + index / 100)),
  ]);
  insert('rss_interests', [{ label: 'グラフィックス', prompt: 'x' }, { label: '', prompt: 'x' }, { label: '使わない', prompt: 'x', enabled: 0 }, { label: 'グラフィックス', prompt: '同じ名前' }, ...Array.from({ length: 22 }, (_, index) => ({ label: `関心 ${index}`, prompt: 'x' }))]);
  insert('ai_articles', [
    { title: '記事', body_md: SPACES.repeat(40), for_date: '2026-01-02', tags: '[{"category":"言語","value":" C++ "},{"category":" ","value":"x"},{"category":"y","value":5},null,"x",{"category":"z","value":"Rust"}]' },
    { title: 'タグなし', body_md: '短い', for_date: null, tags: '{oops' }, ...Array.from({ length: 22 }, (_, index) => ({ title: `前の記事 ${index}`, body_md: 'x', for_date: `2025-12-${String(index + 1).padStart(2, '0')}`, tags: null })),
  ]);
  insert('recommendation_not_useful', [{ stable_key: 'url:https://refused.test/', title: '断ったもの', url: 'https://refused.test/', reason: 'もう読んだ' }, { stable_key: 'x', title: 'URL なし', url: '', reason: '要らない' }]);
}

const item = (more) => ({ url: 'https://good.test/', title: ' 題名 ', why: ' 理由 ', expected_value: ' 効き目 ', agent_kinds: ['git_commits'], axis: 'stagnation', ...more });
const GOOD = [
  item(), item({ axis: 'news_antenna', agent_kinds: ['news', 'news', 'x', 5, null] }), item({ axis: 'x', agent_kinds: ['bookmarks', 'ai_articles'] }), item({ axis: undefined, agent_kinds: 'news' }), item({ url: ' http://trim.test/ ', title: 5, why: null, expected_value: undefined }),
  item({ title: ' ' }), item({ url: 'ftp://x' }), item({ url: 5 }), item({ url: 'https://refused.test/' }), item({ url: 'https://refused.test/x' }), item({ title: 'Cloudflare の 502 を直す' }), item({ why: 'cloudflare', expected_value: 'BAD Gateway' }),
  item({ title: 'Cloudflare 5020 件' }), item({ title: 'Cloudflare の502を直す', url: 'https://jp502.test/' }), item({ title: '502 だけ' }), item({ title: 'cloudflare x502 502x _502' }), null, 'x', 5, [1], [],
];
const start = (force) => ({ method: 'POST', path: '/api/recommendations/run', body: force ? { force } : {} });
// 作り終わるまで待ち、画面に出る中身を比べる
const made = { path: '/api/recommendations', until: (body) => body.running === false, rewrite: (body) => body.replace(/"duration_ms":\d+/g, '"duration_ms":0') };
const run = (id) => ({ path: `/api/recommendations/runs/${id}`, rewrite: (body) => body.replace(/"duration_ms":\d+/g, '"duration_ms":0') });
const fixRow = (table, row) => (table === 'recommendation_runs' && row.duration_ms !== null ? { ...row, duration_ms: 0 } : row);

const SCRIPTED = { 'llm.recommendation_agent.provider': 'gamma', 'llm.recommendation_synthesize.provider': 'gamma' };
/** scene は偽の API の振る舞い。unpaired な要求を見ないのは、途中で打ち切る組だけ。 */
const scenario = ({ name, synthesis = '', scene = 'scripted', settings = SCRIPTED, empty = false, requests = [start(), made, run(1)], is_cut: isCut = false }) => ({
  name,
  setup: async () => {
    const api = await startFakeApi();
    return {
      requests, fixRow,
      seed: (db) => {
        saveSettings(db, { ...settings, 'llm.gamma.base_url': `${api.base}/${scene}/v1` });
        if (!empty) materials(db, synthesis);
      },
      check: () => (isCut ? [] : api.unpaired()), stop: async () => api.close(),
    };
  },
});

const cancel = { method: 'POST', path: '/api/recommendations/cancel' };
export const setup = scenario({ synthesis: GOOD, requests: [start(), made, run(1), start(true), { ...made, note: '同じ秒に始めたか次の秒かで、最新とみなす回が変わる', mask: ['run'] }, run(2)] }).setup;
export const variants = [
  ...Object.entries({
    fenced: `どうぞ\n\`\`\`json\n${JSON.stringify(GOOD.slice(0, 2))}\n\`\`\`\n以上 [注]`, 'broken-fence': `\`\`\`json\n{oops}\n\`\`\` ${JSON.stringify(GOOD.slice(0, 1))}`, 'open-fence': `\`\`\`json\n${JSON.stringify(GOOD.slice(0, 3))}`, bare: `前 ${JSON.stringify(GOOD.slice(0, 1))} 後`,
    object: { url: 'https://x.test/' }, 'object-in-fence': `\`\`\`\n{"a":1}\n\`\`\` ${JSON.stringify(GOOD.slice(0, 1))}`, text: 'ありません', null: 'null', nothing: '',
  }).map(([name, synthesis]) => scenario({ name, synthesis })),
  scenario({ name: 'no-material', empty: true }),
  scenario({ name: 'agents-fail', settings: { ...NO_CLAUDE, 'llm.recommendation_synthesize.provider': 'gamma', 'llm.recommendation_agent.model': 'haiku', 'llm.recommendation_synthesize.model': 'my-model' } }),
  scenario({ name: 'claude-args', settings: ECHO_CLAUDE }),
  scenario({ name: 'synthesis-fails', settings: { ...NO_CLAUDE, 'llm.recommendation_agent.provider': 'gamma' }, requests: [start(), made, run(1), start(), made] }),
  scenario({ name: 'cancelled', scene: 'hangs', is_cut: true, requests: [start(), start(), { path: '/api/recommendations' }, cancel, cancel, start(), start(true), { path: '/api/recommendations' }] }),
];
