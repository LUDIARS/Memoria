// Discord の発言・コマンド・ボタン・活動の記録: 偽の Discord から両方の本体へ同じ出来事を流し、REST に届いた要求・DB の行・経路の応答を比べる
import { BOT, GUILD, SELF, idOf, member, message, press, presence, reaction, textChannel, voice } from '../lib/fake-discord.mjs';
import { ID, emits, next, says, scenario, uses } from '../lib/discord-scenario.mjs';
import { actioTask } from '../lib/fake-actio.mjs';
import { replyMark } from '../lib/fake-llm-api.mjs';

const TASK = (more) => replyMark({ action: 'task', title: '読んだ題名', due_at: '2030-01-02T03:04:00+09:00', category: '買い物, memo ,仕事', details: ' くわしく ', ...more });
/** Bot の最後の返信 */
const lastReply = (discord) => discord.calls.findLast(({ path, method }) => method === 'POST' && path.endsWith('/messages')).reply;
const pressLast = (id, button, from, note = 'ボタン') => ({ note, run: (discord) => { const on = lastReply(discord); discord.emit('INTERACTION_CREATE', press(id, on.channel_id, button(on, discord), message(on.id, on.channel_id, on.content, { from: BOT.id }), from)); } });
const finishButton = (_on, discord) => discord.calls.findLast(({ body }) => body?.components?.[0]?.components?.[0]?.custom_id?.startsWith('memoria_task_done:')).body.components[0].components[0].custom_id;

const MESSAGES = [
  // 活動の記録だけ
  says('activity', 'ただの発言 https://a.test/', 0), says('5000', 'カテゴリの外 https://a.test/', 0), says('task', 'ほかの人', 0, { from: '77' }), says('task', 'Bot', 0, { author: { id: '78', username: 'x', discriminator: '0', bot: true } }),
  says('activity', 'あ'.repeat(1100), 0),
  // タスク
  says('task', `牛乳を買う ${TASK()}`, 1), { ...pressLast(next(), finishButton, '77', 'ほかの人の「完了」'), calls: 1 }, { ...pressLast(next(), () => 'memoria_task_done:abc', SELF, '壊れた番号'), calls: 1 }, { ...pressLast(next(), () => 'memoria_task_done:999', SELF, '違う番号'), calls: 1 },
  { ...pressLast(next(), finishButton, SELF, '「完了」'), calls: 3 }, { ...pressLast(next(), finishButton, SELF, 'もう一度「完了」'), calls: 1 }, { ...pressLast(next(), () => 'other', SELF, '知らないボタン'), calls: 0 },
  says('task', '返事が読めない', 1), says('task', `期日なし ${replyMark({ action: 'memo', title: '', due_at: null, category: '', details: null })}`, 1), says('task', `今日 ${TASK({ due_at: new Date().toISOString(), category: null })}`, 1),
  says('task', `過ぎた ${TASK({ due_at: '2020-01-02T03:04:05Z', title: '長い'.repeat(100), details: '細'.repeat(300) })}`, 1), says('task', `読めない期日 ${TASK({ due_at: 'あした' })}`, 1), says('task', '', 1), says('task', '@everyone を含む', 1),
  // メモ・しおり
  says('memo', ' メモ @here ', 1), says('memo', '', 1),
  { note: '返信で済みにする', calls: 2, run: (discord) => { const task = discord.calls.findLast(({ body }) => body?.components); discord.emit('MESSAGE_CREATE', message(idOf('reply'), ID.task, 'できた', { type: 19, message_reference: { message_id: task.reply.id, channel_id: ID.task, guild_id: GUILD } })); } },
  says('memo', '知らないものへの返信', 1, { type: 19, message_reference: { message_id: '1', channel_id: ID.memo, guild_id: GUILD } }),
  // 中身で決める
  says('recommend', `タスクらしい ${TASK()}`, 1), says('recommend', `メモらしい ${replyMark({ action: 'memo', title: '短いメモ' })}`, 1), says('recommend', `しおりらしい ${replyMark({ action: 'bookmark' })}`, 0), says('recommend', `何でもない ${replyMark({ action: 'none' })}`, 0),
  says('recommend', `知らない働き ${replyMark({ action: 'x', title: 'y' })}`, 0), says('recommend', `読めない ${replyMark('{oops}')}`, 0), says('recommend', '', 0),
];
const marked = next();
const reacts = (note, calls, ...what) => ({ note, calls, run: (discord) => discord.emit('MESSAGE_REACTION_ADD', reaction(marked, ID.task, ...what)) });
const ACTIVITIES = [
  { note: 'リアクションで済みにする発言', calls: 1, run: (discord) => discord.emit('MESSAGE_CREATE', message(marked, ID.task, `済みにする ${TASK({ title: '印' })}`)) },
  reacts('違う絵文字', 0, '👍'), reacts('ほかの人の印', 0, '✅', { from: '77' }), reacts('自分の印', 2, '✅'), reacts('もう済んだ印', 0, '✔️'),
  emits('MESSAGE_REACTION_ADD', reaction('8001', '5000', 'custom', { emojiId: '123' })), emits('MESSAGE_REACTION_ADD', reaction('8002', '5000', null, { emojiId: '124' })),
  emits('PRESENCE_UPDATE', presence('online')), emits('PRESENCE_UPDATE', presence('online'), 0, '同じ在席'), emits('PRESENCE_UPDATE', presence('idle', [{ id: 'g', name: 'ゲーム', type: 0, details: '面 1', created_at: 5 }, { id: 'c', name: 'Custom Status', type: 4, state: '休み', created_at: 6 }])),
  emits('PRESENCE_UPDATE', presence('idle', [{ id: 'g', name: 'ゲーム', type: 0, details: '面 2', created_at: 5 }], { client_status: { desktop: 'idle', mobile: 'online' } })), emits('PRESENCE_UPDATE', { ...presence('dnd'), user: { id: '77' } }), emits('PRESENCE_UPDATE', presence('offline', [], { client_status: {} })),
  emits('VOICE_STATE_UPDATE', voice('5001')), emits('VOICE_STATE_UPDATE', voice('5001', { self_mute: true, self_stream: true })), emits('VOICE_STATE_UPDATE', voice('5002', { self_deaf: true, self_video: true })), emits('VOICE_STATE_UPDATE', voice(null)),
  emits('VOICE_STATE_UPDATE', { ...voice('5001'), user_id: '77', member: member('77') }),
  emits('CHANNEL_UPDATE', { ...textChannel('5000', '新しい名前'), guild_id: GUILD }), says('5000', '名前の変わったチャンネル', 0), emits('THREAD_CREATE', { id: '5100', guild_id: GUILD, parent_id: ID.task, name: '話題', type: 11, message_count: 0, member_count: 1, thread_metadata: { archived: false, auto_archive_duration: 60, archive_timestamp: '2026-01-01T00:00:00.000Z', locked: false } }), says('5100', 'スレッドの中', 0),
];
const COMMAND_STEPS = [
  uses('task', { text: ' 頼む ', due: '2030-05-06T07:08' }), uses('task', { text: '期日なし' }), uses('task', { text: ' ' }), uses('memo', { text: 'メモ' }), uses('memo', { text: 'ほかの人' }, 1, '77'),
  uses('mmtask', {}), uses('mmtask', { query: 'ABC' }), uses('mmtask', { query: '無い言葉' }), uses('mmtask', { query: 'タスク' }), uses('mmtask', {}, 1, '77'), uses('unknown', {}, 0),
];
const today = () => new Date(Date.now() + 9 * 3_600_000).toISOString().slice(0, 10);
const TASKS = [
  actioTask('a', { title: 'abc の作業', category: '仕事', deadline: '2026-01-05T00:00', description: ` 説明\n\n${'長'.repeat(120)}` }), actioTask('b', { title: '進行中', status: 'in_progress', description: 'xAbCx', deadline: `${today()}T23:59` }), actioTask('c', { title: '済み abc', status: 'done' }), actioTask('d', { title: '目標 abc', kind: 'goal' }),
  ...Array.from({ length: 24 }, (_, index) => actioTask(`many-${index}`, { title: `タスク その ${index}`, category: index % 2 ? 'ABC' : null })),
];

const { setup } = scenario({ after: [{ note: '知らせ', calls: 1 }], steps: [...MESSAGES, ...ACTIVITIES], requests: [{ path: '/api/discord/config' }, { path: '/api/tasks' }, { path: '/api/activity-events?limit=60' }, { method: 'POST', path: '/api/discord/announce', body: { text: ' 知らせ @everyone ' } }, { method: 'POST', path: '/api/rss/discord-post' }] });
export { setup };
export const variants = [
  scenario({ name: 'commands', steps: COMMAND_STEPS, actio: { tasks: TASKS } }),
];
