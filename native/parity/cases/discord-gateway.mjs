// Discord とのつなぎ: チャンネルの用意、切れたときのつなぎ直し (続きから・始めから)、心拍の返事が無いとき、送りすぎの制限、断られたとき
import { textChannel } from '../lib/fake-discord.mjs';
import { CATEGORY, ID, says, scenario } from '../lib/discord-scenario.mjs';

const count = (discord, op) => discord.frames.filter((frame) => frame.op === op).length;
/** 何かをして、つなぎ直しの文 (resume か identify) がもう 1 つ届くまで待つ */
const reconnects = (note, op, run) => {
  const before = new Map();
  return { note, run: (discord) => { before.set(discord, count(discord, op)); run(discord); }, until: (discord) => count(discord, op) > before.get(discord) };
};
const NEW_CHANNELS = 11;

const staysAway = { note: '3 秒待つ', run: () => new Promise((resolve) => { setTimeout(resolve, 3000); }) };

const RECONNECTS = [
  says('memo', '始め', 1), reconnects('つなぎ直しの頼み', 'resume', (discord) => discord.send('reconnect')), says('memo', '続きから', 1), reconnects('不明な失敗で切れる', 'resume', (discord) => discord.disconnect(4000)),
  reconnects('ふいに切れる', 'resume', (discord) => discord.cut()), says('memo', 'また続きから', 1), reconnects('相手の都合で切れる', 'resume', (discord) => discord.disconnect(1001)), reconnects('番号の食い違い', 'identify', (discord) => discord.disconnect(4007)), says('memo', '始めから', 1),
  reconnects('続きを受け付けない', 'identify', (discord) => discord.send('invalidSession', false)), reconnects('続きを頼み直す', 'resume', (discord) => discord.send('invalidSession', true)), reconnects('ふつうに閉じる', 'identify', (discord) => discord.disconnect(1000)), says('memo', '最後', 1),
];

const LIMITS = {
  '一度に送りすぎ': (tries) => tries < 2 && [429, { message: 'x', retry_after: 0.2, global: false }, { 'retry-after': '1' }], '全体の送りすぎ': (tries) => tries < 1 && [429, { message: 'x', retry_after: 0.3, global: true }], '相手の不調': (tries) => tries < 2 && [502, { message: 'x' }], 'ずっと不調': () => [500, { message: 'x' }],
  断られる: () => [403, { code: 50013, message: 'Missing Permissions' }], '使い切った': () => [200, { id: '1', channel_id: ID.memo, content: '' }, { 'x-ratelimit-limit': '1', 'x-ratelimit-remaining': '0', 'x-ratelimit-reset-after': '0.5', 'x-ratelimit-bucket': 'b' }],
};
const limited = (call, calls) => {
  const [, rule] = Object.entries(LIMITS).find(([name]) => call.body?.content === `メモ登録: ${name}`) ?? [];
  return rule?.(calls.filter((other) => other !== call && other.body?.content === call.body.content).length) || null;
};

const other = (id, name, more) => textChannel(id, name, { parent_id: CATEGORY, ...more });
const hasClosed = { note: '諦める', until: (discord) => count(discord, 'closed') > 0 };

const { setup } = scenario({ steps: RECONNECTS, frames: true });
export { setup };
export const variants = [
  scenario({ name: 'new-guild', guild: {}, steps: [{ note: '静か' }], ready: NEW_CHANNELS, frames: true }),
  scenario({
    name: 'half-made', ready: 1 + 5, steps: [],
    guild: { channels: [{ ...textChannel(CATEGORY, 'Memoria'), type: 4 }, { ...textChannel('2001', '別'), type: 4 }, other('3100', 'task'), textChannel('3101', 'memo', { parent_id: '2001' }), { ...other('3102', 'meal'), type: 2 }, other('3103', '名前を変えた'), other('3104', 'news')] },
    settings: { 'discord.category_id': '1', 'discord.channel.bookmark_id': '3103', 'discord.channel.news_id': '999', 'features.discord.autoproc.recommend': '0' },
  }),
  scenario({ name: 'no-guild', guild: { id: '1001' }, ready: 0, steps: [], more: () => null }),
  scenario({ name: 'no-heartbeat-answer', heartbeatMs: 300, steps: [reconnects('心拍の返事が無い', 'resume', (discord) => discord.acknowledge(false)), { note: '返事が戻る', run: (discord) => { discord.acknowledge(true); return staysAway.run(); } }, says('memo', 'そのあと', 1)] }),
  scenario({ name: 'limits', more: limited, steps: [says('memo', '一度に送りすぎ', 3), says('memo', '全体の送りすぎ', 2), says('memo', '相手の不調', 3), says('memo', 'ずっと不調', 4), says('memo', '断られる', 1), says('memo', '使い切った', 1), says('memo', '使い切ったあと', 1)] }),
  scenario({ name: 'forbidden', more: (call) => (call.method === 'POST' ? [403, { code: 50013, message: 'Missing Permissions' }] : null), guild: {}, ready: 1, steps: [] }),
  scenario({ name: 'wrong-token', more: (call) => (call.path === '/gateway/bot' ? [401, { code: 0, message: '401: Unauthorized' }] : null), ready: 0, frames: true, steps: [staysAway] }),
  scenario({ name: 'forbidden-intents', ready: 1, frames: true, steps: [{ note: '切られる', run: (discord) => discord.disconnect(4014) }, hasClosed, staysAway], requests: [{ path: '/api/discord/config' }] }),
  scenario({ name: 'off', settings: { 'features.discord.enabled': '0' }, ready: -1, steps: [staysAway] }),
];
