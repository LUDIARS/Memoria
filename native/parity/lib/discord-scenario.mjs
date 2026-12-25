// Discord の見比べの組み立て: サーバーの中身・設定・場面を流す組。偽の Discord は fake-discord.mjs
import { DISCORD_ON, GUILD, SELF, command, frameDifferences, idOf, message, startFlow, startDiscordPair, textChannel } from './fake-discord.mjs';
import { startActioPair } from './fake-actio.mjs';
import { markedReply, saveSettings, startFakeApi } from './fake-llm-api.mjs';
import { startOutside } from './outside.mjs';

export const CATEGORY = '2000';
export const KINDS = ['activity', 'task', 'memo', 'bookmark', 'meal', 'recommend', 'announce', 'news', 'briefing'];
export const ID = Object.fromEntries(KINDS.map((kind, index) => [kind, String(3000 + index)]));
export const CHANNELS = [{ ...textChannel(CATEGORY, 'Memoria'), type: 4 }, ...KINDS.map((kind) => textChannel(ID[kind], kind, { parent_id: CATEGORY })), textChannel('5000', '雑談'), { ...textChannel('5001', '通話'), type: 2 }, { ...textChannel('5002', '別の通話'), type: 2 }];
// 時計で動く投稿は、それを見る組でだけ入れる
export const QUIET = { 'features.discord.monitor': '0', 'briefing.enabled': '0', 'books.import_state': JSON.stringify({ lastImportedOn: null, lastImportedCount: 0, lastReminderOn: new Date().toISOString().slice(0, 10) }) };
const COMMANDS = 1;

const seedWith = (settings) => (db) => saveSettings(db, { ...DISCORD_ON, ...QUIET, ...settings });
/** メモから作ったタスクは、その日の日記と、日記を写した検索の材料に、何時何分かを書く。2 つの版は少しずれて動くので、分の変わり目をまたぐことがある */
const maskMinute = (text) => text?.replace(/^\d\d:\d\d (?=タスク発行: )/gm, '<HH:MM> ');
/** 在席と通話の記録の番号には、いまの時刻が入る */
export const fixRow = (table, row) => {
  if (table === 'diary_entries') return { ...row, notes: maskMinute(row.notes) };
  if (table === 'clever_search_sources') return { ...row, content: maskMinute(row.content) };
  if (table === 'activity_events') return { ...row, ref_id: row.ref_id?.replace(new RegExp(`^${SELF}:\\d{13}$`), `${SELF}:<時刻>`) };
  return row;
};
/** Node 版は、移していないタスクの棚卸しのコマンドも登録する */
const answer = (more = () => null) => (call, calls) => {
  if (call.path.endsWith('/commands')) call.body = call.body.filter(({ name }) => name !== 'task-review');
  return more(call, calls);
};

/** どの LLM の仕事も、偽の API に頼む。返事は、依頼文に混ざった印で決まる */
const BY_API = Object.fromEntries(['discord_route', 'summarize', 'domain_classify', 'page_summary', 'meal_vision', 'meal_calorie', 'recommendation_agent', 'recommendation_synthesize', 'rss_digest', 'rss_score', 'rss_summarize', 'book_bib_lookup', 'book_suggest'].map((task) => [`llm.${task}.provider`, 'gamma']));
const booksAt = (base) => ({ MEMORIA_GOOGLE_BOOKS_BASE: `${base}/google`, MEMORIA_NDL_SEARCH_BASE: `${base}/ndl`, MEMORIA_OPENBD_BASE: `${base}/openbd`, MEMORIA_RAKUTEN_BOOKS_BASE: `${base}/rakuten` });

/** 食事の写真の場所は、本体ごとに違う */
const maskPhoto = (body) => body.replace(/@\/[^"\s]*\/meals\/(\d+)-[0-9a-f]{8}/g, '<data>/meals/$1');

/** 場面を流す組。steps は場面の並びか、それを作る関数。after は、requests のあとに届いているはずのもの */
export const scenario = ({ name, settings = {}, guild = { channels: CHANNELS }, steps, requests = [{ path: '/api/discord/config' }], more, frames = false, ready = COMMANDS, actio, env = {}, seed = () => {}, heartbeatMs, sessionsLeft, after = [{ note: '要求のあと' }], row = (_table, value) => value, check = () => [], outside = null }) => ({
  name,
  setup: async ({ serverDir }) => {
    const discord = await startDiscordPair({ serverDir, guild, answer: answer(more), heartbeatMs, sessionsLeft });
    const tasks = await startActioPair(actio ?? {});
    const api = await startFakeApi({ replyTo: markedReply, mask: maskPhoto });
    const ownSettings = typeof settings === 'function' ? await settings() : settings;
    const web = outside && await startOutside(outside, { headers: ['host'] });
    if (outside && !web) console.log(`note ${name}: 偽の Web サーバの番地がこの端末に無いので、場面を流していない (lib/outside.mjs)`);
    const stepsAt = (base) => (outside && !web ? [] : typeof steps === 'function' ? steps(base) : steps);
    return {
      requests: typeof requests === 'function' ? requests(web?.base) : requests, fixRow: (table, value) => row(table, fixRow(table, value)), env: { ...env, ...web && booksAt(web.base) },
      envs: discord.envs.map((own, side) => ({ ...own, ...tasks.envs[side] })),
      seed: (db, dir) => {
        seedWith({ 'llm.gamma.base_url': `${api.base}/custom/v1`, ...BY_API, ...ownSettings })(db);
        seed(db, dir, web?.base);
      },
      watch: async () => {
        const flow = startFlow(discord.pair);
        const problems = await flow.play([{ note: '起動', calls: 1 + ready, sorted: true }, ...stepsAt(web?.base)]);
        return { finish: async () => [...problems, ...await flow.play(after)] };
      },
      check: () => [...tasks.check(), ...web?.check() ?? [], ...api.unpaired(), ...frames ? frameDifferences(discord.pair) : [], ...check(discord.pair)],
      stop: async () => { await Promise.all([discord.stop(), tasks.stop(), web?.stop()]); api.close(); },
    };
  },
});

let serial = 7000;
export const next = () => String(serial += 1);
export const says = (channel, content, calls, more) => { const id = next(); return { note: `#${channel}: ${content.slice(0, 40)}`, calls, run: (discord) => discord.emit('MESSAGE_CREATE', message(id, ID[channel] ?? channel, content, more)) }; };
export const emits = (event, data, calls = 0, note = event) => ({ note, calls, run: (discord) => discord.emit(event, data) });
export const uses = (name, options, calls = 1, from) => { const id = next(); return { note: `/${name} ${JSON.stringify(options ?? {})}`, calls, run: (discord) => discord.emit('INTERACTION_CREATE', command(id, ID.activity, name, options, from)) }; };

