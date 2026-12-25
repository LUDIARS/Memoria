// Discord への投稿と登録: しおり・食事・本・おすすめ・ニュース・日記・ブリーフィング・状態のカード・帰宅と出発の知らせと、時刻の来る投稿
import { refusedAs } from '../lib/compare.mjs';
import { idOf, message } from '../lib/fake-discord.mjs';
import { CHANNELS, ID, next, scenario, uses } from '../lib/discord-scenario.mjs';
import { actioTask } from '../lib/fake-actio.mjs';
import { replyMark } from '../lib/fake-llm-api.mjs';
import { photoSamples } from '../photo-samples.mjs';

const post = (path, body) => ({ method: 'POST', path, body });
const day = (offset = 0, timeZone = 'Asia/Tokyo') => new Date(Date.now() + offset * 86_400_000).toLocaleDateString('sv-SE', { timeZone });

// ---- しおりと食事
const page = (title) => (_req, res) => { res.writeHead(200, { 'content-type': 'text/html; charset=utf-8' }); res.end(`<html><head>${title === null ? '' : `<title>${title}</title>`}</head><body><p>${'本文 '.repeat(50)}</p></body></html>`); };
const DISH = { description: 'カレー', calories: 700, items: [], nutrients: {} };
const photo = (_req, res) => { res.writeHead(200, { 'content-type': 'image/jpeg' }); res.end(photoSamples[0]); };
const pages = () => ({ '/page': page('題名'), '/none': page(null), '/photo.jpg': photo, '/huge.jpg': (_req, res) => { res.writeHead(200); res.end(Buffer.alloc(13 * 1024 * 1024)); }, '/gone.jpg': (_req, res) => { res.writeHead(404); res.end('x'); } });
const file = (url, filename, type) => ({ id: idOf(url, filename), filename, size: 5, url, proxy_url: url, content_type: type });
const registering = (base) => {
  const sends = (channel, content, calls, attachments = [], note = '') => { const id = next(); return { note: `#${channel}: ${content} ${attachments.map(({ filename }) => filename).join()} ${note}`, calls, run: (discord) => discord.emit('MESSAGE_CREATE', message(id, ID[channel], content, { attachments })) }; };
  return [
    sends('bookmark', `これ ${base}/page> と`, 1), sends('bookmark', `${base}/page`, 1, [], '2 度目'), sends('memo', `メモの中の ${base}/page`, 1), sends('recommend', `(${base}/none)`, 1), sends('bookmark', 'http:// https:/x', 0), sends('bookmark', 'http://127.0.0.1:1/', 1),
    sends('meal', 'おいしい "昼"', 1, [file(`${base}/photo.jpg`, 'ひる "ごはん".jpg', 'image/jpeg')]), sends('meal', '', 1, [file(`${base}/x.txt`, 'x.txt', 'text/plain'), file(`${base}/photo.jpg`, 'b.PNG', 'image/PNG')]), sends('recommend', `${base}/page`, 1, [file(`${base}/photo.jpg`, 'c.jpg', 'image/jpeg')]),
    sends('meal', '', 1, [file(`${base}/gone.jpg`, 'd.jpg', 'image/jpeg')]), sends('meal', '', 1, [file(`${base}/huge.jpg`, 'e.jpg', 'image/jpeg')]), sends('meal', '写真なし', 0, [file(`${base}/x.txt`, 'x.txt', undefined)]),
  ];
};
const PHOTO_NAME = /\b(\d+)-[0-9a-f]{8}\.(jpg|png)/g;
const settled = { path: '/api/queue', until: (body) => Object.values(body).every((queue) => typeof queue !== 'object' || queue === null || !queue.depth && !queue.running), rewrite: () => '' };

// ---- 本
const json = (res, body) => { res.writeHead(200, { 'content-type': 'application/json' }); res.end(JSON.stringify(body)); };
const volume = (volumeInfo) => ({ volumeInfo });
const bookPages = (base) => ({
  '/google/books/v1/volumes': (req, res) => {
    const words = new URL(req.url, base).searchParams.get('q');
    if (words.includes('inauthor')) return json(res, { items: [volume({ title: '次の本', authors: ['山田'], publishedDate: day(1), infoLink: 'https://books.test/a?x=1' }), volume({ title: 'その次の本', authors: ['山田'], publishedDate: day(3), infoLink: 'javascript:alert(1)' })] });
    return json(res, words.includes('ある本') ? { items: [volume({ title: 'ある本', authors: ['山田'], publisher: 'G 社', publishedDate: '2026-03', industryIdentifiers: [{ type: 'ISBN_13', identifier: '9784061234567' }] })] } : { items: [] });
  },
  '/ndl/api/opensearch': (_req, res) => { res.writeHead(200, { 'content-type': 'application/xml' }); res.end('<rss><channel></channel></rss>'); },
  '/openbd/v1/get': (_req, res) => json(res, [null]),
});
const rates = (book, stars, from) => { const id = next(); return { note: `★${stars} (${book})`, calls: 1, run: (discord) => discord.emit('INTERACTION_CREATE', ratePress(id, `book-rate:${book}:${stars}`, from)) }; };
const ratePress = (id, button, from = '42') => ({ id, application_id: '9001', token: `token-${id}`, version: 1, type: 3, guild_id: '1000', channel_id: ID.activity, member: { user: { id: from, username: 'x', discriminator: '0' }, permissions: '0', roles: [] }, locale: 'ja', entitlements: [], authorizing_integration_owners: {}, context: 0, data: { custom_id: button, component_type: 2 }, message: message('1', ID.activity, '前の文', { from: '9000' }) });
const BOOK_STEPS = [
  uses('books', {}), uses('book-suggest', {}), uses('book-new', {}, 2), uses('book', { title: 'ある本' }, 2), rates(1, 5), rates(1, 5, '77'), rates(99, 3), { ...rates(1, 6), calls: 0 }, uses('book', { title: '知らない本', author: '田中', rating: 2, memo: '感想' }, 2), uses('book', { title: '読了の本', rating: 4 }, 2),
  uses('books', {}), uses('books', { query: '本' }), uses('books', { query: '無い' }), uses('book-new', {}, 2), uses('book-new', {}, 2), uses('book-suggest', { refresh: true }, 2), uses('book-suggest', {}), uses('book-suggest', { refresh: false }), uses('books', {}, 1, '77'),
];

// ---- おすすめ・ニュース
const item = (more) => ({ url: 'https://good.test/', title: '題名', why: '理由', expected_value: '効き目', agent_kinds: ['git_commits'], axis: 'stagnation', ...more });
const RECOMMENDED = [item(), item({ url: `https://long.test/${'x'.repeat(200)}`, title: '長'.repeat(100), why: 'わ'.repeat(200), expected_value: 'き'.repeat(100) }), item({ url: 'https://c.test/', why: '' }), item({ url: 'https://d.test/' }), item({ url: 'https://e.test/', axis: 'news_antenna', why: '', expected_value: '' }), item({ url: 'https://f.test/', axis: 'news_antenna', expected_value: '' })];
const recommends = (items) => (db) => db.prepare("INSERT INTO bookmarks (id, url, title, html_path, status, created_at) VALUES (1, 'https://b.test/', ?, 'x', 'done', datetime('now'))").run(`印 ${replyMark(`分析 ${replyMark(items)}`)}`);
const LONG_NEWS = ['# 見出し', ...Array.from({ length: 30 }, (_, i) => `${i}: ${'字'.repeat(150)}`), '長'.repeat(2500), '', '😀終わり'].join('\n');
const digest = (date, content) => (db) => db.prepare('INSERT INTO rss_digests (date, content) VALUES (?, ?)').run(date, content);
const maskRun = (table, row) => (table === 'recommendation_runs' && row.duration_ms !== null ? { ...row, duration_ms: 0 } : row);

// ---- 時刻の来る投稿。日記は昼までしか送らないので、いまが朝の地域の時計で動かす
const HOURS_WEST = (new Date().getUTCHours() - 8 + 24) % 24;		// いまを 8 時台にするずらし方
const MORNING = `Etc/GMT${HOURS_WEST > 12 ? `-${24 - HOURS_WEST}` : `+${HOURS_WEST}`}`;
const clockAt = (ms) => new Date(ms).toLocaleTimeString('sv-SE', { timeZone: MORNING, hour: '2-digit', minute: '2-digit' });
/** 時刻の来る投稿は、起動してつながってから 60 秒後に初めて時計を見る。その「分」を設定に書く。分の変わり目に当たりそうなら、少し待ってから始める */
async function onTime() {
  const FIRST_LOOK_MS = 63_000;
  while ((Date.now() + FIRST_LOOK_MS) / 1000 % 60 < 8 || (Date.now() + FIRST_LOOK_MS) / 1000 % 60 > 50) await new Promise((resolve) => { setTimeout(resolve, 1000); });
  const time = clockAt(Date.now() + FIRST_LOOK_MS);
  return { ...OFF_SECTIONS, 'briefing.enabled': '1', 'books.import_state': '{}', 'features.discord.news_time': time, 'features.discord.recommend_time': time, 'features.discord.diary_summary_hour': '0', 'features.discord.diary_summary_minute': '0' };
}
const waits = (note, ms, calls) => ({ note, calls, sorted: true, run: () => new Promise((resolve) => { setTimeout(resolve, ms); }) });

const DISCORD_RULES = [
  { id: 'to-task', name: '鍵', event: 'depart', includeTasks: false, message: '鍵を閉めた？ @everyone', destinations: [{ kind: 'discord', channel: 'task' }] }, { id: 'to-both', name: '帰宅', event: 'arrive', includeTasks: false, destinations: [{ kind: 'discord', channel: 'announce' }, { kind: 'line' }] },
];
const briefing = { ...post('/api/briefing/test', {}), rewrite: () => '' };
const OFF_SECTIONS = Object.fromEntries(['train', 'weather', 'news', 'environment', 'disaster'].map((name) => [`briefing.section.${name}`, '0']));

const { setup } = scenario({
  outside: pages, steps: registering, settings: { 'llm.meal_vision.provider': 'gamma' }, requests: [settled, { path: '/api/bookmarks' }],
  row: (table, row) => (table === 'meals' ? { ...row, photo_path: row.photo_path.replace(PHOTO_NAME, '$1-<乱数>.$2') } : row),
});
export { setup };
const MONITORED = { 'features.discord.monitor': '1', 'discord.channel.monitor_id': '3900', 'features.discord.monitor.message_id': '600' };
/** 「次の通知まで」は、移していないタスクの通知の時刻なので、C++ 版には無い */
const monitored = (isGone) => (call) => {
  if (call.body?.embeds) call.body.embeds[0].fields = call.body.embeds[0].fields.filter(({ name }) => name !== '次の通知まで');
  if (!isGone || !call.path.endsWith('/messages/600')) return null;
  call.isIgnored = true; // 消えていると分かるのが、Node 版は読むとき、C++ 版は書き換えるとき
  return [404, { code: 10008, message: 'Unknown Message' }];
};
const monitor = (name, more, settings) => scenario({ name, more, settings: { ...MONITORED, ...settings }, ready: 2, steps: [], requests: [], guild: { channels: [...CHANNELS, { ...CHANNELS[1], id: '3900', name: 'monitor' }] }, actio: { tasks: [actioTask('a', { deadline: '2020-01-01T00:00' }), actioTask('b'), actioTask('c', { deadline: `${day()}T23:59`, status: 'in_progress' })] } });

export const variants = [
  monitor('monitor', monitored(false)), monitor('monitor-gone', monitored(true)), monitor('monitor-first', monitored(false), { 'features.discord.monitor.message_id': '' }),
  scenario({ name: 'books', outside: bookPages, steps: BOOK_STEPS, requests: [{ path: '/api/books' }, { path: '/api/books/new-releases' }] }),
  scenario({ name: 'recommend', seed: recommends(RECOMMENDED), steps: [uses('recommend', {}, 2)], requests: [{ ...post('/api/discord/recommend/post-now'), intended: (json) => ({ ...json, count: json.count - 1 }) }], row: maskRun, after: [{ note: '頼まれた投稿', calls: 5 }] }),
  scenario({ name: 'recommend-nothing', seed: recommends([]), steps: [uses('recommend', {}, 2)], requests: [post('/api/discord/recommend/post-now')], row: maskRun }),
  scenario({ name: 'recommend-off', settings: { 'features.discord.autoproc.recommend': '0' }, steps: [uses('recommend', {}, 1)], requests: [] }),
  scenario({ name: 'recommend-no-llm', settings: { 'llm.recommendation_agent.provider': 'algorithm' }, steps: [uses('recommend', {}, 2)], requests: [{ ...post('/api/discord/recommend/post-now'), intended: ({ ok, reason }) => ({ ok, error: reason, reason }) }] }),
  scenario({ name: 'news', seed: digest(day(), LONG_NEWS), steps: [], requests: [post('/api/rss/discord-post'), post('/api/discord/announce', { text: 'あ'.repeat(2000) })], after: [{ note: 'まとめ', calls: 7 }] }),
  scenario({ name: 'news-made', seed: (db) => { digest(day(-1), '昨日のまとめ')(db); db.exec("INSERT INTO rss_feeds (id, url, title, enabled) VALUES (1, 'a', '新聞', 0)"); db.prepare("INSERT INTO rss_articles (feed_id, guid, url, title, fetched_at, published_at) VALUES (1, 'g', 'x', ?, datetime('now'), datetime('now'))").run(`記事 ${replyMark('作ったまとめ')}`); }, steps: [], requests: [post('/api/rss/discord-post')], after: [{ note: '作ったまとめ', calls: 2 }] }),
  scenario({ name: 'news-nothing', steps: [], requests: [post('/api/rss/discord-post')] }), scenario({ name: 'news-off', settings: { 'features.discord.news': '0', 'features.discord.announce': '0' }, steps: [], requests: [post('/api/rss/discord-post'), refusedAs(409, post('/api/discord/announce', { text: 'x' })), post('/api/discord/announce', {}), post('/api/discord/announce', { text: ' ' })] }),
  scenario({ name: 'no-mention', settings: { 'features.discord.mention_notify': '0' }, steps: [], requests: [post('/api/discord/announce', { text: 5 })], after: [{ note: '呼びかけなし', calls: 1 }] }),
  scenario({ name: 'briefing', settings: OFF_SECTIONS, actio: { tasks: [actioTask('a')] }, steps: [], requests: [briefing, briefing], after: [{ note: '1 度目は送り、2 度目は書き換える', calls: 2 }] }),
  scenario({ name: 'briefing-gone', settings: { ...OFF_SECTIONS, 'briefing.discord.channel_id': ID.briefing, 'briefing.discord.message_ids': '["501",5,"502"]' }, steps: [], requests: [briefing], after: [{ note: '数が違えば、消して送り直す', calls: 3 }] }),
  scenario({ name: 'briefing-lost', more: (call) => (call.method === 'PATCH' || call.method === 'DELETE' ? [404, { code: 10008, message: 'Unknown Message' }] : null), settings: { ...OFF_SECTIONS, 'briefing.discord.channel_id': ID.briefing, 'briefing.discord.message_ids': '["501"]' }, steps: [], requests: [briefing], after: [{ note: '書き換えられなければ、消して送り直す', calls: 3 }] }),
  scenario({ name: 'home', steps: [], requests: [{ method: 'PUT', path: '/api/home-presence', body: { rules: DISCORD_RULES } }, post('/api/home-presence/rules/to-task/test', {}), post('/api/home-presence/rules/to-both/test', {})], after: [{ note: '出発と帰宅', calls: 2 }] }),
  scenario({
    name: 'on-time', env: { TZ: MORNING }, actio: { tasks: [actioTask('a'), actioTask('b')] }, settings: onTime,
    seed: (db) => {
      digest(day(0, MORNING), '朝のまとめ')(db);
      recommends(RECOMMENDED.slice(0, 2))(db);
      db.prepare("INSERT INTO diary_entries (date, status, highlights, summary) VALUES (?, 'done', ' ', ?)").run(day(-1, MORNING), ` ${'日記の要約 '.repeat(400)}`);
      db.exec("INSERT INTO book_new_releases (watch_kind, watch_value, title, title_key, authors_json, published_on, url, source, found_at) VALUES ('author', '山田', '新しい本', '新しい本', '[\"山田\"]', '2026-01-02', 'https://x.test/', 'ndl', '2026-01-01')");
    },
    steps: [waits('時刻の来る投稿', 93_000, 8)], requests: [], row: maskRun,
  }),
];
