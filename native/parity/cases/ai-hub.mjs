// AI ハブ: 記事・ネタ・助言の一覧と直し方、LLM への依頼文、Tabula への写し。返事は、材料の文に書いた印で決める (lib/fake-llm-api.mjs)
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { once } from 'node:events';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { text } from 'node:stream/consumers';

import { withoutPaging } from '../lib/fake-actio.mjs';
import { ECHO_CLAUDE, NO_CLAUDE, replyMark, saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';
import { refused, refusedAs } from '../lib/compare.mjs';

const DAY = '2026-01-02';
/** その仕事だけを、起動できない claude に頼む */
const failing = (task) => ({ [`llm.${task}.provider`]: 'claude', ...NO_CLAUDE });
const GAMMA = Object.fromEntries(['article_topics', 'article_write', 'article_tags', 'ai_advice'].map((task) => [`llm.${task}.provider`, 'gamma']));

// ---- 記事・ネタ・助言の行 ----
const SOURCES = [{ kind: 'git_commit', ref: 'abc123', repo: ' Memoria ' }, { kind: 'claude_code_prompt', ref: 'uuid', repo: null }, { kind: 'x', ref: 'y' }, { kind: 'git_commit', ref: 'def', repo: 'Memoria' }];
const TAGS = [{ category: '言語', value: ' C++ ' }, { category: 'プロジェクト', value: 'Memoria' }, { category: 'x y', value: 'z' }, { category: ' ', value: 'x' }, { category: 'x', value: 5 }, null, 'x', { value: 'x' }];
const article = (more) => ({ title: '題名', body_md: '本文', topic_key: null, source_refs: null, origin: 'digest', for_date: DAY, tags: null, note_id: null, created_at: '2026-01-03T00:00:00.000Z', ...more });
const rawJson = (body, more = {}) => JSON.stringify({ title: '中の題名', body_md: body, ...more });
const ARTICLES = [
  article({ title: '全部ある "引用" \\と\n改行', body_md: `  本文\n\n\n\n続き\n\n`, topic_key: 'a:b', source_refs: JSON.stringify(SOURCES), tags: JSON.stringify(TAGS), note_id: 'n-1' }),
  article({ title: '壊れた列', source_refs: '{oops', tags: '{"a":1}', for_date: null }), article({ title: '配列でない列', source_refs: '{}', tags: '[]', for_date: '', origin: 'requested' }),
  article({ title: '/\\:*?"<>|', body_md: '', for_date: null, created_at: '日付でない' }), article({ title: '  a / b -- c\t\u3000d - ', body_md: '\n x \n', for_date: ' 2026-01-05T01:02:03Z ' }), article({ title: '', body_md: '題名が無い', for_date: 'x', source_refs: '[{},{"kind":" ","ref":5,"repo":true}]' }),
  article({ title: `${'長'.repeat(59)}-続き`, body_md: '長い題名' }), article({ title: `${'長'.repeat(60)}`, tags: JSON.stringify([{ category: '言語', value: 'a:b' }]) }), article({ title: '\u0001制御\u007f文字\u0085', origin: '' }), article({ title: "it's (a) *b* ~c!", for_date: '2026-01-04' }),
  article({ title: '同じ日 1', for_date: '2025-12-31', created_at: '2026-01-01T00:00:00.000Z' }), article({ title: '同じ日 2', for_date: '2025-12-31', created_at: '2026-01-02T00:00:00.000Z' }), article({ title: 'x y z と衝突', tags: '[{"category":"x","value":"y z"},{"category":"x y","value":"z"}]' }),
  // 直すもの
  article({ body_md: rawJson('# 頭の題名\n\n本文です') }), article({ body_md: rawJson('見出しなし') }), article({ body_md: rawJson('見出しなし', { title: ' ' }) }), article({ body_md: rawJson('  ') }), article({ body_md: rawJson(5) }), article({ body_md: '{"a":1}' }), article({ body_md: '{oops' }), article({ body_md: '{oops}' }),
  article({ body_md: '{"title":"t" "body_md" : "# 緩い\\n\\n中身 \\"引用\\" です" } ' }), article({ body_md: '{"title":"t","body_md":"生の\n改行"}' }), article({ body_md: '{,"body_md":""}' }), article({ body_md: '{,"body_md":"}' }), article({ body_md: '{"body_md" "x" ,"body_md":"2 つ目","z":"最後"}' }), article({ body_md: '{"body_md":"a","body_md"\u3000:\n"b"  }x}' }),
  article({ body_md: rawJson('```markdown\n# 囲み\n中\n```') }), article({ body_md: '```json\n{}\n```' }),
  // タグを付け直すもの
  article({ title: `タグ ${replyMark('```JSON\n[{"category":" 言語 ","value":" Rust "},{"category":"知らない","value":"x"},{"category":"その他","value":"x"},{"value":"y"},{"category":"言語","value":""},{"category":5,"value":"z"},null,"x"]\n```')}`, tags: '[{"category":"プロジェクト","value":"Memoria"}]' }),
  article({ title: 'タグ', body_md: `${'前'.repeat(3900)}${'後😀'.repeat(200)}` }), article({ title: `前置き ${replyMark('はい [{"category":"内容タイプ","value":"設計"}] です')}`, tags: '[{"category":"プロジェクト","value":"設計"},{"category":"プロジェクト","value":"設計"}]' }),
];
const SEEDS = [
  { title: '古いネタ', status: 'pending', created_at: '2026-01-01T00:00:00Z' }, { title: '断ったネタ', status: 'dismissed', created_at: '2026-01-02T00:00:00Z' }, { title: '壊れた出所', source_refs: 'x', status: 'pending', created_at: '2026-01-03T00:00:00Z' },
  { title: '頼むネタ', summary: `要約 ${replyMark(`\n\n# 書いた記事 ##\n\n本文 ${replyMark([{ category: '技術領域', value: 'DB' }, { category: 'プロジェクト', value: 'Memoria' }])}`)}`, angle: '角度', source_refs: JSON.stringify(SOURCES), for_date: DAY, status: 'pending', created_at: '2026-01-04T00:00:00Z' },
  { title: '返事が空', source_refs: '[]', status: 'requested', created_at: '2026-01-05T00:00:00Z' }, { title: '出所に null', source_refs: '[null]', status: 'pending', created_at: '2026-01-06T00:00:00Z' },
];

const insert = (db, table, rows) => {
  for (const row of rows) db.prepare(`INSERT INTO ${table} (${Object.keys(row).join(', ')}) VALUES (${Object.keys(row).map(() => '?').join(', ')})`).run(...Object.values(row));
};
const diary = (date, more = {}) => ({ date, status: 'done', summary: `要約 ${date}`, ...more });
function seedRows(db) {
  insert(db, 'ai_articles', ARTICLES);
  insert(db, 'ai_article_seeds', SEEDS);
  insert(db, 'diary_entries', [diary('2025-12-26'), diary('2025-12-27', { summary: '長'.repeat(600) + '続き' }), diary('2025-12-31', { summary: '', work_content: '作業の中身' }), diary('2026-01-01', { summary: null, status: 'pending' }), diary(DAY), diary('2026-01-03')]);
}

// 続けて作った行は、同じミリ秒に入ったかどうかで並びが変わる
const byId = (body) => JSON.stringify(JSON.parse(body, (_, value) => (Array.isArray(value) && value[0]?.created_at ? value.sort((a, b) => a.id - b.id) : value)));
const get = (path) => ({ path });
const made = (path) => ({ path, rewrite: byId });
const post = (path, body, more = {}) => ({ method: 'POST', path, body, ...more });
const LISTS = [
  ...['', '?limit=2', '?limit=0', '?limit=-3', '?limit=x', '?limit=1e9', '?limit=1.5', '?limit=2&tag=x%20y:z', '?limit=2.9&tag=x+y:z', '?tag=%E8%A8%80%E8%AA%9E:C%2B%2B', '?tag=%20%E8%A8%80%E8%AA%9E%20:%20C%2B%2B%20&tag=%E3%83%97%E3%83%AD%E3%82%B8%E3%82%A7%E3%82%AF%E3%83%88:Memoria', '?tag=%E8%A8%80%E8%AA%9E:a:b', '?tag=:x&tag=x:&tag=x&tag', '?tag=no:no',
    '?from=2026-01-01', '?to=2026-01-02', '?from=2025-12-31&to=2025-12-31', '?from=x&to=2026-1-1', '?from=2026-01-02&to=2026-01-02&tag=%E8%A8%80%E8%AA%9E:a:b'].map((query) => get(`/api/ai/articles${query}`)),
  get('/api/ai/tags'), ...['1', '2', '999', 'x', '1.5', '%20', '1e0', '-1', 'Infinity'].map((id) => get(`/api/ai/articles/${id}`)),
  ...ARTICLES.slice(0, 12).map((_, index) => get(`/api/ai/articles/${index + 1}/export.md`)), get('/api/ai/articles/999/export.md'), get('/api/ai/articles/x/export.md'),
  ...['', '?status=', '?status=dismissed', '?status=none', '?status=pending&status=done'].map((query) => get(`/api/ai/seeds${query}`)), get('/api/ai/advice/latest'),
  ...['', '?from=2026-01-01', '?from=2025-12-01&to=2026-12-31', '?from=2026-01-02&to=2026-01-01', '?from=2026-01-02&to=x'].map((query) => get(`/api/ai/digest/candidates${query}`)),
];
const KEY = '01234567-89ab-4cde-8f01-23456789abcd';
const knowledge = { title: ' ナレッジ ', body_md: ' 中身 ', source_url: 'https://k.test/日本?x=1' };
const put = (key, body, headers = {}) => ({ method: 'PUT', path: `/api/ai/articles/imports/${key}`, body, headers });
const EDITS = [
  put(KEY, knowledge), put(KEY, { ...knowledge, title: '2 度目' }), put(KEY.replace('4cde', '5cde'), knowledge), put(KEY.toUpperCase(), knowledge), put(KEY.replace('8f01', 'cf01'), knowledge), put(`${KEY}0`, knowledge),
  ...[{ title: ' ' }, { title: 5 }, { body_md: '' }, { source_url: 'x' }, { source_url: 'ftp://x.test/' }, { source_url: 'javascript:alert(1)' }, { source_url: 5 }, { source_url: 'https://' }].map((more) => put(KEY.replace('0123', 'aaaa'), { ...knowledge, ...more })),
  put(KEY.replace('0123', 'aaaa'), '{oops'), put(KEY.replace('0123', 'aaaa'), 'null'), put(KEY.replace('0123', 'aaaa'), [knowledge]), refused(put(KEY.replace('0123', 'bbbb'), knowledge, { origin: 'https://evil.test' })), put(KEY.replace('0123', 'cccc'), { ...knowledge, body_md: '長い本文'.repeat(200_000) }),
  post('/api/ai/articles/repair-bodies'), get('/api/ai/articles?limit=500'), post('/api/ai/articles/repair-bodies'),
  ...['1', '2', '999', 'x'].map((id) => post(`/api/ai/seeds/${id}/dismiss`)), get('/api/ai/seeds?status='),
];

// ---- 記事を作る ----
const wrote = (text, tags) => replyMark(`${text}\n\n${replyMark(tags)}`);
const topic = (title, summary, more = {}) => ({ title, summary, angle: ` 角度 ${title}`, topicKey: `k:${title}`, sourceRefs: [{ kind: 'git_commit', ref: title, repo: 'Memoria' }], ...more });
const TOPICS = [
  topic(' 一つ目 ', wrote('# 題名を付けた ## \n本文\n```cpp\nint x;\n```', [{ category: '言語', value: 'C++' }])),
  topic('囲みつき', wrote('```Markdown \n\n  # 囲みの題名\n\n囲みの本文\n```', 'タグなし'), { topicKey: 5, sourceRefs: [null, 'x', { kind: 'k' }, { ref: 'r', repo: 5 }, { kind: 5, ref: '' }, { kind: 'a', ref: 'b', repo: ' Ergo ' }, { kind: 'a', ref: 'c', repo: 'Ergo' }] }),
  topic('本文が空', '', { sourceRefs: 'x' }), topic('題名だけ', wrote('# だけ', '[]')), topic('5 つ目', 5, { angle: null }), topic('6 つ目', '残り'), topic(' ', 'x'), topic(5, 'x'), null, 'x', [], { title: '最小' },
];
const event = (time, kind, source, content) => ({ occurred_at: time, kind, source, content });
const digestRows = (reply) => (db) => insert(db, 'activity_events', [
  event('2026-01-02T03:04:05.000Z', 'git_commit', 'Memoria', `直し\n\n  本文\t ${'長'.repeat(290)}😀続き`), event('2026-01-01T15:00:00Z', 'claude_code_prompt', null, null), event('2026-01-02 14:59:59', 'other', '', ' '), event('2026-01-02T15:00:00Z', 'git_commit', 'x', '次の日'), event('2026-01-02', 'x', 'y', '時刻なし'),
  event('2026-01-02T05:00:00Z', 'git_commit', 'Memoria', replyMark(reply).slice(0, 5)),
]);
/** 話題の返事は、作業の記録のファイルに書く (活動の記録の行は 300 文字で切れる) */
const digest = ({ name, reply = TOPICS, settings = {}, isPaired, requests = [post('/api/ai/digest/run-now', { date: ` ${DAY} ` }), made('/api/ai/articles'), made('/api/ai/seeds?status=')], log }) => scenario({
  name, settings, requests, isPaired, log: log ?? `\ufeff作業の記録 ${replyMark(reply)}\n${'続き'.repeat(300)}`, seed: digestRows(reply),
});

/** 返事から題材を読めないとき。Node 版は、題材の無い日と同じ空の 200 を返す */
const UNREADABLE_DIGEST = [refusedAs(500, post('/api/ai/digest/run-now', { date: DAY })), made('/api/ai/articles'), made('/api/ai/seeds?status=')];

// ---- 写す先の Tabula と、タスクの Actio ----
/** 写せない題名と、その返事。写せない依頼は C++ 版だけに送る */
const TITLES = { '失敗する': 500, '転送する': 302, '形が違う': 200, '読めない': 200 };
async function startServices() {
  const calls = [];
  const server = createServer(async (req, res) => {
    const body = await text(req);
    const headers = Object.fromEntries(['origin', 'authorization', 'content-type', 'accept'].map((name) => [name, name === 'accept' && !req.url.startsWith('/api/tasks') ? undefined : req.headers[name]]));
    calls.push(JSON.stringify([req.method, withoutPaging(req.url), headers, body]));
    const reply = (status, value, more = {}) => res.writeHead(status, { 'content-type': 'application/json', ...more }).end(typeof value === 'string' ? value : JSON.stringify(value));
    if (req.url.startsWith('/api/tasks')) {
      const status = new URL(req.url, 'http://x').searchParams.get('status');
      const task = (index) => ({ id: `${status}-${index}`, title: `${status} のタスク ${index} ${'長'.repeat(100)}`, description: null, status: status === 'todo' ? 'open' : 'in_progress', kind: 'task', creatorType: 'human', deadline: index % 2 ? '2026-01-0' + (index % 9 + 1) : null, category: null, createdAt: `2026-01-01T00:00:${String(index).padStart(2, '0')}Z`, updatedAt: '2026-01-01T00:00:00Z', pluginId: null, pluginRef: null });
      return reply(200, { tasks: Array.from({ length: status === 'todo' ? 20 : 35 }, (_, index) => task(index)) });
    }
    const title = JSON.parse(body).bundle.note.title;
    if (title === '読めない') return reply(200, '<html>');
    if (title === '形が違う') return reply(200, { note: { id: 5 }, url: 'x' });
    return reply(TITLES[title] ?? 200, { note: { id: '日本 語/&1', title }, url: 'http://127.0.0.1:1/x', more: [1] }, { location: '/elsewhere' });
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  const unpaired = () => [...Map.groupBy(calls, (call) => call)].filter(([, all]) => all.length % 2 !== 0).map(([call, all]) => `${call.slice(0, 1500)} が ${all.length} 回`);
  return { base: `http://127.0.0.1:${server.address().port}`, calls, unpaired, stop: () => server.close() };
}

/** 印の無い依頼にも返事をする (空の返事は、C++ 版だけが失敗にする)。isPaired: 両方が同じ依頼を LLM に出すか。C++ 版だけに送る要求の組では false */
function scenario({ name, seed = () => {}, settings = {}, requests, log, env = () => ({}), isPaired = true, fixRow }) {
  return {
    name, fixRow,
    setup: async () => {
      const [api, services] = [await startFakeApi({ unmarked: '印の無い依頼への返事' }), await startServices()];
      const logs = mkdtempSync(join(tmpdir(), 'memoria-session-logs-'));
      if (log) writeFileSync(join(logs, `${DAY}.md`), log);
      return {
        requests, env: { MEMORIA_SESSION_LOG_DIR: logs, ...env(services.base) },
        seed: (db) => { saveSettings(db, { ...GAMMA, 'llm.gamma.base_url': `${api.base}/scripted/v1`, ...settings }); seed(db); },
        check: () => (isPaired ? [...api.unpaired(), ...services.unpaired().filter((call) => !Object.keys(TITLES).some((title) => call.includes(title)))] : []),
        stop: async () => { api.close(); services.stop(); rmSync(logs, { recursive: true, force: true }); },
      };
    },
  };
}

const TRANSCRIBED = [
  article({ title: '', tags: JSON.stringify([{ category: '言語', value: 'C++' }, { category: '言語', value: 'C++' }, { category: '長', value: '長'.repeat(80) }, ...Array.from({ length: 40 }, (_, index) => ({ category: 't', value: String(index) }))]) }),
  article({ title: '長'.repeat(210), body_md: '本文 "引用" \n\u2028' }), ...Object.keys(TITLES).map((title) => article({ title })),
];
const transcribe = (id, headers = {}) => ({ method: 'POST', path: `/api/ai/articles/${id}/transcribe`, headers });
const host = (extra) => ({ host: 'localhost:9000', ...extra });
const TRANSCRIPTIONS = [
  transcribe(1, host()), transcribe(2, host({ 'x-forwarded-proto': ' HTTPS , http' })), transcribe(2, { host: 'localhost:443', 'x-forwarded-proto': 'https' }), transcribe(2, { host: 'localhost:80', 'x-forwarded-proto': 'ftp' }), transcribe(2, { host: '[::1]:80', 'x-forwarded-proto': 'https' }),
  ...[3, 4, 5, 6].map((id) => refusedAs(502, transcribe(id, host()))), ...[999, 'x'].map((id) => transcribe(id, host())), ...['same-origin', 'none'].map((site) => transcribe(1, host({ 'sec-fetch-site': site }))), ...['cross-site', 'same-site'].map((site) => refused(transcribe(1, host({ 'sec-fetch-site': site })))), refused(transcribe(1, host({ origin: 'https://evil.test' }))), get('/api/ai/articles'),
];
const seedTranscribed = (db) => insert(db, 'ai_articles', TRANSCRIBED);

const HOUR = 3_600_000;
const recent = (hours) => new Date(Date.now() - hours * HOUR).toISOString().slice(0, 19).replace('T', ' ');
const adviceRows = (reply, isEmpty) => (db) => {
  if (isEmpty) return;
  seedRows(db);
  insert(db, 'activity_events', [event(recent(2), 'git_commit', 'Memoria', `助言 ${replyMark(reply)}`.slice(0, 119) + '長い'), event(recent(1), 'git_commit', null, ''), ...Array.from({ length: 90 }, (_, index) => event(recent(3 + index / 10), 'git_commit', 'r', `変更 ${index}`)), event(recent(200), 'git_commit', 'old', 'x')]);
  insert(db, 'recommendation_runs', [{ started_at: '2026-01-01 00:00:00', status: 'done', results_json: '[1]' }, { started_at: '2026-01-02 00:00:00', status: 'done', results_json: `[${'"長い"'.repeat(600)}]` }, { started_at: '2026-01-03 00:00:00', status: 'error', results_json: 'x' }]);
  insert(db, 'rss_digests', [{ date: '2026-01-01', content: '古い' }, { date: '2026-01-02', content: `ニュース ${replyMark(reply)}` }]);
};
const advise = (date) => post('/api/ai/advice/run-now', { date });
const actio = (base) => ({ ACTIO_URL: base, ACTIO_API_TOKEN: 'token' });

const lists = scenario({ requests: [...LISTS, ...EDITS], seed: seedRows });
export const setup = lists.setup;
export const variants = [
  scenario({ name: 'empty', requests: LISTS.filter((_, index) => index % 7 === 0).concat(get('/api/ai/tags'), get('/api/ai/seeds'), get('/api/ai/advice/latest'), post('/api/ai/articles/repair-bodies'), post('/api/ai/articles/retag')) }),
  scenario({ name: 'retag', seed: seedRows, requests: [post('/api/ai/articles/retag', { id: 30 }), post('/api/ai/articles/retag', { id: 999 }), post('/api/ai/articles/retag', { id: '30' }), get('/api/ai/articles?limit=500'), post('/api/ai/articles/retag', '{oops'), get('/api/ai/tags')] }),
  scenario({ name: 'retag-fails', seed: seedRows, settings: failing('article_tags'), requests: [post('/api/ai/articles/retag', {})] }),
  scenario({ name: 'seeds', seed: seedRows, requests: [post('/api/ai/seeds/4/request'), post('/api/ai/seeds/4/request'), post('/api/ai/seeds/5/request'), post('/api/ai/seeds/6/request'), post('/api/ai/seeds/x/request'), post('/api/ai/seeds/99/request'), get('/api/ai/seeds?status='), get('/api/ai/articles')] }),
  digest({ name: 'digest' }), ...['0.5', '1', '99', 'x', '-1', ''].map((max) => digest({ name: `digest-max-${max}`, settings: { 'ai_digest.max_articles': max } })),
  ...Object.entries({ text: 'ありません', object: { title: 'x' }, 'broken-fence': '```\n[oops]\n```\n[{"title":"外"}]', prefixed: 'はい [{"title":"前置き"}] です [注]', empty: '' }).map(([name, reply]) => digest({ name: `digest-${name}`, reply, isPaired: false, requests: UNREADABLE_DIGEST })),
  digest({ name: 'digest-write-fails', settings: failing('article_write') }), digest({ name: 'digest-fails', settings: failing('article_topics') }), digest({ name: 'digest-echo', isPaired: false, requests: UNREADABLE_DIGEST, settings: { ...failing('article_topics'), ...ECHO_CLAUDE } }),
  digest({ name: 'digest-dates', log: ' \n', isPaired: false, requests: [{ date: 'きのう' }, { date: '2020-01-01' }, { date: 5 }, '{oops', undefined].map((body) => refusedAs(500, post('/api/ai/digest/run-now', body))) }),
  scenario({ name: 'transcribe', seed: seedTranscribed, requests: TRANSCRIPTIONS, env: (base) => ({ MEMORIA_TABULA_URL: base }) }),
  scenario({ name: 'transcribe-shared', seed: seedTranscribed, requests: TRANSCRIPTIONS, env: (base) => ({ MEMORIA_TABULA_MODE: 'shared', TABULA_URL: `${base}/base`, TABULA_PUBLIC_URL: 'https://tabula.test/x', TABULA_IMPORT_TOKEN: ' key ' }) }),
  ...Object.entries({ none: {}, mode: { MEMORIA_TABULA_MODE: 'x' }, outside: { MEMORIA_TABULA_URL: 'http://a.test/' }, password: { MEMORIA_TABULA_URL: 'http://a:b@localhost/' }, 'no-token': { MEMORIA_TABULA_MODE: 'shared', TABULA_URL: 'http://localhost:1/', TABULA_PUBLIC_URL: 'https://a.test' } })
    .map(([name, env]) => scenario({ name: `transcribe-${name}`, seed: seedTranscribed, requests: [refusedAs(502, transcribe(1, host()))], env: () => env })),
  scenario({ name: 'advice', seed: adviceRows(' 助言の本文 '), requests: [advise(DAY), get('/api/ai/advice/latest'), advise('きょう'), advise('2026-03-01'), post('/api/ai/advice/run-now')], env: actio }),
  scenario({ name: 'advice-empty', seed: adviceRows('', true), requests: [advise(DAY)], env: actio }), scenario({ name: 'advice-echo', seed: adviceRows('x'), settings: { ...failing('ai_advice'), ...ECHO_CLAUDE }, requests: [advise(DAY)], env: actio }),
  scenario({ name: 'advice-fails', seed: adviceRows('x'), settings: failing('ai_advice'), requests: [advise(DAY), get('/api/ai/advice/latest')], env: actio }),
  // タスクの置き場に届かないとき。Node 版は 500、C++ 版は読めなかったと断って書く
  scenario({ name: 'advice-no-actio', seed: adviceRows('x'), isPaired: false, requests: [{ ...advise(DAY), onlyNative: ({ status }) => status === 200 }], fixRow: (table, row) => (table === 'ai_advice' ? null : row) }),
];
