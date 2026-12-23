// 偽の Discord。Gateway (WebSocket) と REST を 1 つの番号で待ち、届いた要求と、Gateway へ送られてきた文を残す。
// 本体ごとに 1 つずつ立てて (startDiscordPair)、同じ出来事を流し、届いたものを比べる
import { createHash } from 'node:crypto';
import { once } from 'node:events';
import { createServer } from 'node:http';
import { createRequire } from 'node:module';
import { join } from 'node:path';
import { text } from 'node:stream/consumers';

import { maskNow } from './compare.mjs';

const OP = { dispatch: 0, heartbeat: 1, identify: 2, resume: 6, reconnect: 7, invalidSession: 9, hello: 10, ack: 11 };
const GUILD = '1000';
const BOT = { id: '9000', username: 'memoria-bot', discriminator: '0', avatar: null, bot: true };
const APPLICATION = '9001';

/** 要求の中身から決まる番号。届く順が前後しても、両方の本体に同じ番号を返す */
const idOf = (...parts) => String(10n ** 17n + BigInt(`0x${createHash('sha256').update(parts.join('\n')).digest('hex').slice(0, 14)}`));

/** 既定の値と同じ項目を除く。C++ 版は、どの投稿でも @everyone などを展開させない (allowed_mentions の parse が空) */
function essential(value) {
  if (Array.isArray(value)) return value.map(essential);
  if (value === null || typeof value !== 'object') return value;
  const { allowed_mentions: mentions, ...rest } = value;
  const kept = Object.entries(rest).filter(([key, item]) => item !== undefined && !(['tts', 'enforce_nonce'].includes(key) && item === false) && !(key === 'flags' && item === 0)).map(([key, item]) => [key, essential(item)]);
  if (mentions?.users) kept.push(['allowed_mentions', mentions]);
  return Object.fromEntries(kept.sort(([a], [b]) => (a < b ? -1 : 1)));
}

/**
 * guild は最初に渡すサーバー ({ channels, voice_states, … })。answer({ method, path, body }) が [状態, 本文, 見出し] を返せば、いつもの返事の代わりにする。要求に isIgnored を付ければ、比べない。
 * heartbeatMs は心拍の間隔
 */
export async function startDiscord({ serverDir, guild = {}, answer = () => null, heartbeatMs = 60_000, sessionsLeft = 1000 }) {
  const { WebSocketServer } = createRequire(join(serverDir, 'index.js'))('ws');
  const calls = [];
  const frames = [];
  const sessions = { made: 0 };
  let client = null;
  let sequence = 0;
  let isAcknowledging = true;
  let base = '';
  const send = (op, more) => client?.send(JSON.stringify({ op, d: null, ...more }));
  const emit = (t, d) => {
    sequence += 1;
    const channel = t === 'INTERACTION_CREATE' && guild.channels?.find(({ id }) => id === d.channel_id);
    send(OP.dispatch, { t, s: sequence, d: channel ? { ...d, channel: { ...channel, guild_id: GUILD } } : d });
  };

  const usual = (method, path, body) => {
    const parts = path.split('/').slice(1);
    if (path === '/gateway/bot') return [200, { url: base.replace('http', 'ws'), shards: 1, session_start_limit: { total: 1000, remaining: sessionsLeft, reset_after: 0, max_concurrency: 1 } }];
    if (method === 'DELETE' || method === 'PUT' && parts.includes('reactions') || parts.at(-1) === 'callback') return [204];
    if (method === 'PUT' && parts.at(-1) === 'commands') return [200, body.map((command) => ({ ...command, id: idOf(command.name), application_id: APPLICATION, guild_id: GUILD, version: '1' }))];
    if (parts[0] === 'guilds') return [201, { id: idOf('channel', body.name), guild_id: GUILD, position: 0, permission_overwrites: [], ...body }];
    if (parts[2] === 'messages' || parts[0] === 'webhooks') return [200, { id: parts[3] ?? idOf(path, body?.content ?? 'embeds', calls.filter((call) => call.path === path && !isTaskNotice(call)).length), channel_id: parts[1], author: BOT, content: body?.content ?? '', embeds: [], attachments: [], components: [], mentions: [], mention_roles: [], timestamp: '2026-01-01T00:00:00.000Z', type: 0 }];
    return [404, { code: 10003, message: 'Unknown Channel' }];
  };
  const server = createServer(async (req, res) => {
    const raw = await text(req);
    const [path] = req.url.replace(/^\/v10/, '').split('?');
    const body = raw ? JSON.parse(raw) : undefined;
    const call = { method: req.method, path, authorization: req.headers.authorization ?? null, body: body === undefined ? null : essential(body) };
    if (calls.some((other) => other.path === '/gateway/bot')) call.isRepeated = true;
    calls.push(call);
    const [status, reply, headers] = answer(call, calls) ?? usual(req.method, path, body);
    call.reply = reply;
    res.writeHead(status, { ...reply !== undefined && { 'content-type': 'application/json' }, ...headers }).end(reply === undefined ? '' : JSON.stringify(reply));
  });
  const gateway = new WebSocketServer({ server });
  gateway.on('connection', (socket) => {
    client = socket;
    frames.push({ op: 'connected' });
    socket.on('close', (code) => frames.push({ op: 'closed', code }));
    socket.on('message', (data) => {
      const { op, d } = JSON.parse(data);
      if (op === OP.heartbeat) {
        frames.push({ op: 'heartbeat', d });
        if (isAcknowledging) send(OP.ack);
        return;
      }
      frames.push({ op: Object.keys(OP).find((name) => OP[name] === op), d: { ...d, properties: undefined } });
      if (op === OP.identify) {
        sessions.made += 1;
        sequence = 0;
        emit('READY', { v: 10, user: BOT, guilds: [{ id: GUILD, unavailable: true }], session_id: `session-${sessions.made}`, resume_gateway_url: base.replace('http', 'ws'), shard: [0, 1], application: { id: APPLICATION, flags: 0 } });
        emit('GUILD_CREATE', { id: GUILD, name: 'テスト', owner_id: '1', channels: [], threads: [], members: [], presences: [], voice_states: [], roles: [], emojis: [], stickers: [], ...guild });
      }
      if (op === OP.resume) emit('RESUMED', {});
    });
    send(OP.hello, { d: { heartbeat_interval: heartbeatMs } });
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  base = `http://127.0.0.1:${server.address().port}`;
  return {
    base, calls, frames, emit, sessions,
    send: (name, d) => send(OP[name], { d }),
    disconnect: (code) => client.close(code),
    cut: () => client.terminate(),
    acknowledge: (value) => { isAcknowledging = value; },
    stop: () => new Promise((resolve) => { for (const socket of gateway.clients) socket.terminate(); server.close(resolve); server.closeAllConnections(); }),
  };
}

const QUIET_MS = 250;
const PATIENCE_MS = 10_000;
const pause = (ms) => new Promise((resolve) => { setTimeout(resolve, ms); });
/** Node 版 (discord.js) は、直す・消す前にメッセージを読み直すことがある。C++ 版は読まない */
const isReread = ({ method, path }) => method === 'GET' && /\/messages\/\d+$/.test(path);
/** Node 版は、新しいタスクを #task へも知らせる。C++ 版はタスクの通知を移していない */
const isTaskNotice = ({ body }) => body?.content?.startsWith?.('📝 **タスク登録**') && body.allowed_mentions;
/** C++ 版は、始めからつなぎ直すたびに行き先と残りの回数を聞く。Node 版は覚えておく */
const isAskedAgain = (call) => call.path === '/gateway/bot' && call.isRepeated;
const compared = (calls) => calls.filter((call) => !isReread(call) && !isTaskNotice(call) && !isAskedAgain(call) && !call.isIgnored).map(({ method, path, authorization, body }) => ({ method, path, authorization, body }));

async function waitFor(isDone) {
  const deadline = Date.now() + PATIENCE_MS;
  while (!isDone()) {
    if (Date.now() > deadline) throw new Error('待っていたことが起きない');
    await pause(20);
  }
}

/** calls 個より多く届き、静かになるまで待つ */
async function settle(discord, from, calls) {
  const deadline = Date.now() + PATIENCE_MS;
  let seen = -1;
  while (Date.now() < deadline) {
    const count = compared(discord.calls.slice(from)).length;
    if (count >= calls && count === seen) return;
    seen = count;
    await pause(QUIET_MS);
  }
}

/**
 * play(steps) は、両方に同じ場面を順に流し、届いた要求を場面ごとに比べる。steps は { note, run(discord), calls (Node 版が送るはずの要求の数), sorted (順を問わない), until(discord) (これが真になるまで待つ) }。
 * 戻り値は違いの文
 */
export function startFlow(pair) {
  let from = pair.map(() => 0);
  const play = async (steps) => {
    const problems = [];
    for (const { note, run = () => {}, calls = 0, sorted = false, until = () => true } of steps) {
      try {
        await Promise.all(pair.map(async (discord, side) => {
          await run(discord, side);
          await waitFor(() => until(discord));
          await settle(discord, from[side], calls);
        }));
      } catch (error) {
        return [...problems, `${note}: 流せない (${error.message})`];
      }
      const [expected, actual] = pair.map((discord, side) => {
        const got = compared(discord.calls.slice(from[side])).map((call) => maskNow(JSON.stringify(call)));
        return sorted ? got.sort() : got;
      });
      from = pair.map((discord) => discord.calls.length);
      if (expected.length !== calls) problems.push(`${note}: Node 版の要求が ${calls} 個ではなく ${expected.length} 個\n  ${expected.join('\n  ')}`);
      if (JSON.stringify(expected) !== JSON.stringify(actual)) problems.push(`${note}\n  Node: ${expected.join('\n        ')}\n  C++ : ${actual.join('\n        ')}`);
    }
    return problems;
  };
  return { play };
}

/** Gateway へのつなぎ方と、送られてきた文の並び。心拍は数が揺れるので除く。最後に閉じるのは本体が終わるとき (Node 版は黙って切る) */
export function frameDifferences(pair) {
  const [expected, actual] = pair.map(({ frames }) => frames.filter(({ op }, index) => op !== 'heartbeat' && !(op === 'closed' && index === frames.length - 1)).map(({ op, code, d }) => JSON.stringify({ op, code, ...d && { d: { ...d, large_threshold: undefined, presence: undefined } } })));
  return JSON.stringify(expected) === JSON.stringify(actual) ? [] : [`Gateway のやりとり\n  Node: ${expected.join('\n        ')}\n  C++ : ${actual.join('\n        ')}`];
}

export async function startDiscordPair(options) {
  const pair = [await startDiscord(options), await startDiscord(options)];
  return { pair, envs: pair.map(({ base }) => ({ MEMORIA_DISCORD_API_BASE: base })), stop: () => Promise.all(pair.map((discord) => discord.stop())) };
}

const SELF = '42';
const person = (id) => ({ id, username: `user${id}`, discriminator: '0', avatar: null, global_name: null });
const member = (id) => ({ user: person(id), joined_at: '2020-01-01T00:00:00.000Z', roles: [], deaf: false, mute: false, flags: 0, nick: null, avatar: null, premium_since: null, pending: false });
export const textChannel = (id, name, more = {}) => ({ id, name, type: 0, position: 0, permission_overwrites: [], parent_id: null, ...more });

export const message = (id, channel, content, { from = SELF, ...more } = {}) => ({
  id, channel_id: channel, guild_id: GUILD, author: person(from), member: { ...member(from), user: undefined }, content, attachments: [], embeds: [], mentions: [], mention_roles: [],
  mention_everyone: false, pinned: false, tts: false, timestamp: '2026-01-01T00:00:00.000Z', edited_timestamp: null, type: 0, components: [], ...more,
});
const interaction = (id, channel, from, more) => ({ id, application_id: APPLICATION, token: `token-${id}`, version: 1, guild_id: GUILD, channel_id: channel, member: { ...member(from), permissions: '0' }, locale: 'ja', guild_locale: 'ja', app_permissions: '0', entitlements: [], authorizing_integration_owners: {}, context: 0, ...more });
export const command = (id, channel, name, options = {}, from = SELF) => interaction(id, channel, from, {
  type: 2, data: { id: idOf(name), name, type: 1, options: Object.entries(options).map(([key, value]) => ({ name: key, type: { string: 3, number: 4, boolean: 5 }[typeof value], value })) },
});
export const press = (id, channel, button, on, from = SELF) => interaction(id, channel, from, { type: 3, data: { custom_id: button, component_type: 2 }, message: on });
export const reaction = (messageId, channel, name, { from = SELF, emojiId = null } = {}) => ({ user_id: from, channel_id: channel, message_id: messageId, guild_id: GUILD, member: member(from), emoji: { id: emojiId, name }, burst: false, type: 0 });
export const voice = (channel, more = {}) => ({ guild_id: GUILD, channel_id: channel, user_id: SELF, member: member(SELF), session_id: 'v', deaf: false, mute: false, self_deaf: false, self_mute: false, self_video: false, suppress: false, request_to_speak_timestamp: null, ...more });
export const presence = (status, activities = [], more = {}) => ({ user: { id: SELF }, guild_id: GUILD, status, activities, client_status: { desktop: status }, ...more });

/** 動かすための設定 */
export const DISCORD_ON = { 'features.discord.enabled': '1', 'features.discord.bot_token': 'dummy-bot-token', 'features.discord.self_user_id': SELF, 'features.discord.guild_id': GUILD };

export { APPLICATION, BOT, GUILD, SELF, idOf, member };
