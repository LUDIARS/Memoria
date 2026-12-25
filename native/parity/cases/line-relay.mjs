// LINE の連携 (Concordia 経由)。actio の組のほかは、どちらの本体も Actio につながらない (ACTIO_URL が無い)
import { createHash } from 'node:crypto';

import { actioTask, startActioPair } from '../lib/fake-actio.mjs';

const TOKEN = 'dummy-relay-token';
const LINKED = { type: 'group', groupId: 'Clinked', userId: 'Umember' };
const later = (minutes) => new Date(Date.now() + minutes * 60_000).toISOString();
const PENDING = (letter) => letter.repeat(16);

function seed(db) {
  db.prepare("INSERT INTO app_settings (key, value) VALUES ('features.line_relay.token_hash', ?)").run(createHash('sha256').update(TOKEN).digest('hex'));
  db.exec("INSERT INTO line_relay_links (talk, linked_at) VALUES ('group:Clinked', '2026-01-01T00:00:00.000Z'), ('room:Rleaves', '2026-01-01T00:00:00.000Z')");
  const code = db.prepare('INSERT INTO line_relay_link_codes (code, expires_at, used_at, created_at) VALUES (?, ?, ?, ?)');
  code.run('012345', later(60), null, '2026-01-01T00:00:00.000Z');
  code.run('111111', '2026-01-01T00:00:00.000Z', null, '2026-01-01T00:00:00.000Z');
  code.run('222222', later(60), '2026-01-01T00:00:00.000Z', '2026-01-01T00:00:00.000Z');
  code.run('333333', '読めない', null, '2026-01-01T00:00:00.000Z');
  const pending = db.prepare('INSERT INTO line_relay_pending (id, talk, action, text, expires_at) VALUES (?, ?, ?, ?, ?)');
  pending.run(PENDING('a'), 'group:Clinked', 'diary', '散歩した 😀', later(60));
  pending.run(PENDING('b'), 'group:Clinked', 'diary', '二つ目', later(60));
  pending.run(PENDING('c'), 'group:Clinked', 'task', '牛乳', later(60));
  pending.run(PENDING('d'), 'group:Clinked', 'task', 'やめるもの', later(60));
  pending.run(PENDING('e'), 'group:Clinked', 'diary', '期限切れ', '2026-01-01T00:00:00.000Z');
  pending.run(PENDING('f'), 'room:Rleaves', 'diary', '別のトーク', later(60));
}

// 確認の番号・書いた時刻・コードは毎回変わる
const maskIds = (text) => text.replace(/mm:(yes|no):[\w-]{16}(?=")/g, 'mm:$1:<番号>');
const fixRow = (table, row) => {
  if (table === 'line_relay_pending' && row.id === PENDING('c')) return null;
  if (table === 'app_http_errors') return row.path === '/api/integrations/line/webhook' && row.status === 500 ? null : { ...row, id: 0 };
  if (table === 'line_relay_pending') return { ...row, id: /^(.)\1{15}$/.test(row.id) ? row.id : '<番号>', expires_at: Date.parse(row.expires_at) > Date.now() ? '<先>' : row.expires_at };
  if (table === 'line_relay_link_codes') return { ...row, code: row.used_at ? row.code : '<コード>', expires_at: Date.parse(row.expires_at) > Date.now() ? '<先>' : row.expires_at };
  if (table === 'diary_entries') return { ...row, notes: row.notes.replace(/^\d\d:\d\d /gm, '<時刻> ') };
  if (table === 'app_settings' && row.key === 'features.line_relay.token_hash') return { ...row, value: String(row.value.length) };
  return row;
};

const webhook = (body, headers = {}) => ({ method: 'POST', path: '/api/integrations/line/webhook', body, headers: { authorization: `Bearer ${TOKEN}`, ...headers }, rewrite: maskIds });
const send = (...events) => webhook({ destination: 'Ubot', events });
let serial = 0;
const token = () => `reply-${serial += 1}`;
const says = (text, source = LINKED, message = {}) => ({ type: 'message', replyToken: token(), source, message: { type: 'text', id: 'm', text, ...message } });
const presses = (data, source = LINKED) => ({ type: 'postback', replyToken: token(), source, postback: { data } });
const user = (name) => ({ type: 'user', userId: name });

const TEXTS = [
  'こんにちは', '  タスク 牛乳を買う', 'タスク　全角の空白', 'タスク', 'タスク \n ', 'タスク\n改行\t と\u0001制御\u007f文字', 'タスク牛乳', `タスク ${'😀'.repeat(200)}`, `タスク ${'😀'.repeat(201)}`,
  'にっき 散歩した', '日記　x', 'にっき', '日記帳', `にっき ${'あ'.repeat(1000)}`, `にっき ${'あ'.repeat(1001)}`, 'きょうの タスク', '今日のタスクは', 'つなぐ', 'つなぐ 12345', 'つなぐ 1234567', 'つなぐ 12345a', '\u00a0\ufeffタスク 見えない空白', ' ',
];
const mentioned = (text, ...mentionees) => says(text, LINKED, { mention: { mentionees } });
const self = (index, length, more = {}) => ({ index, length, isSelf: true, ...more });
const MENTIONS = [
  mentioned('@ボット タスク 😀牛乳', self(0, 4)), mentioned('😀@ボット にっき x', self(2, 4), { index: 0, length: 2, isSelf: false }), mentioned('@a @b タスク 二人', self(0, 2), self(3, 2)),
  mentioned('@ボット', self(0, 4)), mentioned('タスク x', self(-1, 2), self(0, 0), self(0, 99), self(0.5, 1), self('0', 1), null, 5, { isSelf: true }), mentioned('タスク 重なる', self(0, 1), self(0, 2)),
  says('タスク x', LINKED, { mention: 'x' }), says('タスク x', LINKED, { mention: { mentionees: {} } }),
];
const ODD_EVENTS = [
  null, 5, [], {}, { type: 'message' }, { ...says('x'), source: null }, { ...says('x'), source: { type: 'user' } }, { ...says('x'), source: { type: 'other', userId: 'x' } }, { ...says('x'), source: { type: 'group', userId: 'x' } },
  { ...says('x'), replyToken: '' }, { ...says('x'), replyToken: 5 }, { ...says('x'), message: null }, says('x', LINKED, { type: 'sticker' }), says(''), says(5), { ...presses('x'), postback: null }, presses(''),
  { type: 'unfollow', source: LINKED, replyToken: 'x' }, { type: 'follow', source: user('Unew') }, { type: 'memberJoined', source: LINKED, replyToken: 'x' }, { type: 'memberLeft', source: LINKED },
];
const greet = (type, source) => ({ type, source, replyToken: token() });
const press = (letter, answer = 'yes') => presses(`mm:${answer}:${PENDING(letter)}`);
const relay = { path: '/api/line/relay' };
const issue = (path, more = {}) => ({ method: 'POST', path: `/api/line/relay/${path}`, body: {}, ...more });
const times = (text) => text.replace(/"expires_at":"[^"]*"/, '"expires_at":"<先>"');

const replied = (text) => ({ status, body }) => status === 200 && body.includes(text);

const requests = [
  relay, ...[{ authorization: '' }, { authorization: 'Bearer x' }, { authorization: TOKEN }, { authorization: `Basic ${TOKEN}` }, { authorization: `Bearer ${TOKEN} x` }, { authorization: `bEARER   ${TOKEN}` }].map((headers) => webhook({ events: [] }, headers)),
  ...['', '{', 'null', '[]', '"x"', '{"events":{}}', '{"destination":"x"}', `\ufeff{"events":[]}`].map((body) => webhook(body)),
  webhook(`{"events":[],"x":"${'あ'.repeat(87_400)}"}`, {}), webhook(`{"events":[],"x":"${'あ'.repeat(80_000)}"}`),
  ...TEXTS.map((text) => send(says(text))), ...MENTIONS.map((event) => send(event)), send(...ODD_EVENTS), ...ODD_EVENTS.map((event) => send(event)),
  // Actio に届かないとき、Node 版は 500 で返事をしない。C++ 版は、失敗したと返事をする
  ...['きょうのタスク', '今日のタスク　'].map((text) => ({ ...send(says(text)), native: replied('うまくできませんでした') })),
  ...['012345', '１１１１１１', '222222', '999999', '012345'].map((code) => send(says(`つなぐ ${code}`, user('Unew')))), send(says('つなぐ 333333\n', user('Uother'))),
  send(says('タスク x', user('Ustranger')), presses('mm:yes:x', user('Ustranger')), greet('follow', user('Ustranger')), greet('join', LINKED)),
  ...[press('a'), press('a'), press('b', 'yes')].map((event) => send(event)),
  // 足せたか分からないとき、Node 版は確認待ちを捨てる。C++ 版は残し、同じ番号のボタンをもう一度出す
  { ...send(press('c')), native: replied('同じタスクは二つになりません') },
  ...[press('d', 'no'), press('d'), press('e'), press('f'), presses('mm:yes:短い'), presses(`mm:maybe:${PENDING('a')}`), presses(`mm:yes:${'a'.repeat(65)}`), presses('x')].map((event) => send(event)),
  { ...send({ ...says('こんにちは'), replyToken: 'same' }, { ...says('にっき x'), replyToken: 'same' }), note: '同じ replyToken' },
  send({ type: 'leave', source: { type: 'room', roomId: 'Rleaves' } }), send({ type: 'leave', source: { type: 'room', roomId: 'Rleaves' } }), { ...send({ type: 'leave', source: LINKED }, says('つなぐ 333333')), note: '離れてからつなぐ' },
  relay, issue('link-code', { rewrite: (text) => times(text).replace(/"code":"\d{6}"/, '"code":"<6 桁>"') }), issue('link-code', { mask: ['code', 'expires_at'] }), issue('token', { mask: ['token'] }), webhook({ events: [] }), relay,
  issue('token', { body: '{}', headers: { 'content-type': 'text/plain' } }), { ...relay, headers: { origin: 'https://evil.test' } }, issue('link-code', { headers: { origin: 'https://evil.test' } }),
];
export { fixRow, requests, seed };

const HOUR = 3_600_000;
const fromNow = (hours) => new Date(Date.now() + hours * HOUR).toISOString();
const localDay = (days) => new Date(Date.now() + (9 + days * 24) * HOUR).toISOString().slice(0, 10);
const DUE_TASKS = [
  actioTask('none'), actioTask('far', { deadline: '2099-01-01' }), actioTask('late', { deadline: '2020-01-02T03:04' }), actioTask('later', { deadline: '2026-01-01T00:00:00Z', status: 'in_progress' }),
  actioTask('same', { deadline: '2020-01-02T03:04', status: 'blocked' }), actioTask('last-minute', { deadline: `${localDay(0)}T23:59` }), actioTask('next-minute', { deadline: `${localDay(1)}T00:00` }),
  actioTask('today', { deadline: localDay(0) }), actioTask('tomorrow', { deadline: localDay(1) }), actioTask('odd', { deadline: '読めない' }), actioTask('empty', { deadline: '' }),
  actioTask('done', { deadline: fromNow(-1), status: 'done' }), actioTask('goal', { deadline: fromNow(-1), kind: 'goal' }), actioTask('very-far', { deadline: '+012345-01-01T00:00:00Z' }),
];

export const variants = [
  {
    name: 'actio', setup: () => startActioPair({ tasks: DUE_TASKS }),
    requests: [send(says('きょうのタスク')), send(press('c')), send(press('c')), send(press('d', 'no')), send(says('今日のタスク'))],
  },
  { name: 'actio-broken', setup: () => startActioPair({ answer: () => [500, { error: 'x' }] }), requests: [send(says('きょうのタスク')), send(press('c')), send(press('c'))] },
  {
    name: 'no-token', requests: [webhook({ events: [] }), relay, issue('token', { mask: ['token'] }), relay, { method: 'DELETE', path: '/api/line/relay/token' }, { method: 'DELETE', path: '/api/line/relay/token' }, webhook({ events: [] })],
  },
  {
    name: 'diary-memo',
    seed: (db) => {
      seed(db);
      const today = new Date(Date.now() + 9 * 3_600_000).toISOString().slice(0, 10);
      db.prepare("INSERT INTO diary_entries (date, notes, status, summary, error) VALUES (?, '前からあるメモ　\n\n', 'done', '本文', 'x')").run(today);
    },
    requests: [send(press('a')), send(press('b'))],
  },
];
