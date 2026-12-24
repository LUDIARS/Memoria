// 画面: 本。書誌の相手と LLM は、books の偽物
import { NO_CLAUDE, saveSettings } from '../lib/fake-llm-api.mjs';
import { both, fixRow, open } from '../lib/screens.mjs';
import { makingSetup, seedEnriching, seedShelf } from './books.mjs';

const PAGE = '/ui/books';
const post = { x: '1' };
const api = (method, path, body, screen, note) => both(method, `/api/books${path}`, body, screen, note);
const CONFIG = { defaultsVersion: 1, enabled: true, weeklyDay: 1, weeklyHour: 8, watchMinRating: 4, maxWatchTargets: 30, newReleaseLookbackDays: 60, newReleaseLookaheadDays: 120, suggestionCount: 12, rakutenApplicationId: 'dummy-app-id', sources: { googleBooks: true, openbd: true, ndl: true, rakuten: false } };

function seedBooks(db) {
  saveSettings(db, { ...NO_CLAUDE, 'books.config': JSON.stringify(CONFIG) });
  const add = db.prepare("INSERT INTO books (id, title, title_key, authors_json, publisher, published_on, rating, review, tags_json, read_on, cover_url, source, created_at, updated_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 'manual', ?, ?)");
  add.run(1, '題 <b>', 'a', '["著者 & A","B"]', '版元', '2026-01', 5, '感想 <script>x</script>\n2 行目', '["SF <i>"]', '2026-01-02', 'https://img.test/a?x=1&y=2', '2026-01-01T00:00:00.000Z', '2026-01-01T00:00:00.000Z');
  add.run(2, '低い評価の本', 'b', '[]', null, null, 2, null, '[]', null, 'javascript:alert(1)', '2026-01-02T00:00:00.000Z', '2026-01-02T00:00:00.000Z'); add.run(3, '評価の無い本', 'c', '["C"]', null, null, null, '', '[]', '2026', null, '2026-01-03T00:00:00.000Z', '2026-01-03T00:00:00.000Z');
  for (let index = 0; index < 65; index += 1) add.run(100 + index, `並ぶ本 ${index}`, `n${index}`, '["たくさん"]', null, null, 4, null, '[]', null, null, `2025-01-01T00:00:${String(index % 60).padStart(2, '0')}.000Z`, '2025-01-01T00:00:00.000Z');
  const release = db.prepare("INSERT INTO book_new_releases (id, watch_kind, watch_value, title, title_key, authors_json, published_on, url, source, found_at) VALUES (?, 'author', ?, ?, ?, '[]', ?, ?, 'openbd', '2026-01-01T00:00:00.000Z')");
  release.run(1, '著者 & A', '新刊 <b>', 'r1', '2026-02-01', 'https://b.test/?a=1&b=2'); release.run(2, 'x', '隠す新刊', 'r2', null, 'javascript:x');
  const suggestion = db.prepare("INSERT INTO book_suggestions (id, title, title_key, authors_json, url, origin, reason, rating, score, generated_at) VALUES (?, ?, ?, '[]', ?, ?, ?, ?, 1, '2026-01-01T00:00:00.000Z')");
  suggestion.run(1, '薦める <b>', 's1', 'https://b.test/', 'llm', 'わけ <i>', null); suggestion.run(2, '売れ筋の本', 's2', null, 'rakuten_ranking', '', 4.55);
}

const edited = (more, form, screen) => api('PUT', '/config', { ...CONFIG, ...more }, { path: `${PAGE}/settings`, form: { enabled: 'on', weeklyDay: '1', weeklyHour: '8', watchMinRating: '4', suggestionCount: '12', googleBooks: 'on', openbd: 'on', ndl: 'on', rakutenApplicationId: 'dummy-app-id', ...form }, ...screen });
/** 出ている欄から外れたもの (undefined) は、送られない */
const settings = (more, form, screen) => { const item = edited(more, form, screen); for (const [name, value] of Object.entries(item.screen.form)) if (value === undefined) delete item.screen.form[name]; return item; };

export const requests = [
  open(PAGE, { shows: ['題 &lt;b&gt;', '著者 &amp; A, B', '★★★★★', '版元 / 2026-01 · 2026-01-02 読了', '&lt;script&gt;', 'SF &lt;i&gt;', 'https://img.test/a?x=1&amp;y=2', '全部で 68 冊 / お気に入り (★4 から) 66 冊', 'もっと表示', '新刊 &lt;b&gt;', '2026-02-01 発売', 'https://b.test/?a=1&amp;b=2', '薦める &lt;b&gt;', 'AI のおすすめ', '楽天の売れ筋', '★4.5', 'まだ取り込んでいません', 'value="1" selected>月曜', 'たくさん ×65'], hides: ['低い評価の本', 'javascript:'] }),
  open(`${PAGE}?offset=60`, { shows: ['並ぶ本'], hides: ['もっと表示', 'id="book-1"'] }), open(`${PAGE}?show=all&q=${encodeURIComponent('評価')}`, { shows: ['低い評価の本', '★★☆☆☆', '評価の無い本', '未評価', '著者不明', '2026 読了', '<option value="all" selected>'], hides: ['id="book-1"', 'javascript:'] }), open(`${PAGE}?q=zzz`, { shows: ['当てはまる本はありません'] }),
  api('PATCH', '/2', { rating: 4 }, { path: `${PAGE}/2/rate`, form: { rating: '4' }, from: `${PAGE}?q=${encodeURIComponent('評価')}`, shows: ['低い評価の本', '★★★★☆'] }), api('PATCH', '/2', { rating: null }, { path: `${PAGE}/2/rate`, form: { rating: '0' }, hides: ['低い評価の本'] }), api('PATCH', '/2', { rating: 9 }, { path: `${PAGE}/2/rate`, form: { rating: '9' }, status: 400 }), api('PATCH', '/999', { rating: 1 }, { path: `${PAGE}/999/rate`, form: { rating: '1' }, status: 404, shows: ['id="failure"'] }),
  open(`${PAGE}/3/delete`, { form: { confirm: '「評価の無い本」を本棚から削除しますか？' }, shows: ['「評価の無い本」を本棚から削除しますか？'] }), api('DELETE', '/3', undefined, { path: `${PAGE}/3/delete`, form: post, from: `${PAGE}?show=all&q=${encodeURIComponent('評価')}`, shows: ['削除しました'], hides: ['評価の無い本'] }), api('DELETE', '/3', undefined, { path: `${PAGE}/3/delete`, form: post, status: 404 }),
  api('POST', '/new-releases/2/dismiss', {}, { path: `${PAGE}/releases/2/hide`, form: post, hides: ['隠す新刊'] }), api('POST', '/new-releases/99/dismiss', {}, { path: `${PAGE}/releases/99/hide`, form: post, status: 404 }), api('POST', '/suggestions/1/dismiss', {}, { path: `${PAGE}/suggestions/1/hide`, form: post, hides: ['薦める &lt;b&gt;'] }), api('POST', '/suggestions/x/dismiss', {}, { path: `${PAGE}/suggestions/x/hide`, form: post, status: 400 }),
  settings({ enabled: false, weeklyDay: 0, weeklyHour: 23, watchMinRating: 5, suggestionCount: 3, rakutenApplicationId: ' new-app-id ', sources: { googleBooks: false, openbd: true, ndl: false, rakuten: true } }, { enabled: undefined, weeklyDay: '0', weeklyHour: '23', watchMinRating: '5', suggestionCount: '3', googleBooks: undefined, ndl: undefined, rakuten: 'on', rakutenApplicationId: ' new-app-id ' }, { shows: ['設定を保存しました', '(★5 から)', 'value="0" selected>日曜', '••••'] }),
  settings({ rakutenApplicationId: '••••p-id' }, { rakutenApplicationId: '••••p-id' }, { shows: ['••••p-id'] }), settings({ weeklyHour: 99 }, { weeklyHour: '99' }, { status: 400, shows: ['id="failure"'] }),
  api('POST', '/import', { text: 'Title,Author\n取り込んだ本,だれか\n題 <b>,', format: 'auto' }, { path: `${PAGE}/import`, form: { text: 'Title,Author\n取り込んだ本,だれか\n題 <b>,' }, shows: ['件を読み取り', '前の取り込み: '] }), open(`${PAGE}/import`, { form: { text: ' \n ' }, status: 400, shows: ['取り込む中身を貼り付けてください'] }), open(`${PAGE}/add`, { form: { title: ' ' }, status: 400, shows: ['題名を書いてください'] }),
];
export { fixRow };
export const seed = seedBooks;

/** 前の画面は、書誌を調べてから、その結果と一緒に登録する */
const added = (title, author, saved, screen) => [
  api('POST', '/lookup', { query: title, ...author && { author } }, { path: `${PAGE}/add`, form: { title: ` ${title} `, author: author ? ` ${author}` : '', rating: '5', review: ' 感想\n2 行目 ' }, shows: ['登録しました'], ...screen }),
  api('POST', '', { title, authors: author ? [author] : [], isbn13: null, publisher: null, series: null, publishedOn: null, coverUrl: null, source: 'manual', rating: 5, review: '感想\n2 行目', ...saved }, { path: PAGE }, '前の画面が続けて送るもの'),
];
const making = () => makingSetup([
  ...added('誰も知らない本 g:empty n:none a:none', '', {}), ...added('著者を書いた本 g:empty n:none a:none', '書いた人', {}),
  api('POST', '/new-releases/check', {}, { path: `${PAGE}/releases/check`, form: post, shows: ['件の著者とシリーズを調べて、新刊が ', 'の新刊'] }), api('POST', '/suggestions/refresh', {}, { path: `${PAGE}/suggestions/make`, form: post, shows: ['候補を ', '件出しました'] }),
], seedShelf);
const filling = () => makingSetup([api('POST', '/enrich-missing', {}, { path: `${PAGE}/fill`, form: post, shows: ['書誌の欠けた ', '冊を補いました'] })], seedEnriching);
const empty = () => ({ requests: [open(PAGE, { shows: ['まだ登録がありません', '新刊はまだありません', '「おすすめを作る」を押すと', '本に評価を付けると'] })], stop: async () => {} });
export const variants = [{ name: 'making', setup: making }, { name: 'filling', setup: filling }, { name: 'empty', setup: empty }].map((one) => ({ fixRow, ...one }));
