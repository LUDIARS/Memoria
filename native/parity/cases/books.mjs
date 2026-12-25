// 本: 本棚・書誌探し・空いた書誌を埋める・新刊・薦める本・読んだ本の取り込み・設定。書誌の相手は偽の Web サーバ、LLM は偽の API。
// 題名や記録のファイルの読み方は llm.mjs の books で比べる
import { NO_CLAUDE, saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';
import { refusedAs } from '../lib/compare.mjs';
import { startOutside } from '../lib/outside.mjs';

const post = (path, body, more) => ({ method: 'POST', path: `/api/books${path}`, body, ...more });
const patch = (id, body) => ({ method: 'PATCH', path: `/api/books/${id}`, body });
const get = (path = '') => ({ path: `/api/books${path}` });
const day = (offset) => new Date(Date.now() + offset * 86_400_000).toLocaleDateString('sv-SE', { timeZone: 'Asia/Tokyo' });

const goodConfig = { enabled: true, weeklyDay: 1, weeklyHour: 8, watchMinRating: 4, maxWatchTargets: 30, newReleaseLookbackDays: 60, newReleaseLookaheadDays: 120, suggestionCount: 12, rakutenApplicationId: 'dummy-app-id', sources: { googleBooks: true, openbd: true, ndl: true, rakuten: true } };
const config = (more, sources) => ({ method: 'PUT', path: '/api/books/config', body: { ...goodConfig, ...more, sources: { ...goodConfig.sources, ...sources } } });
const rawConfig = (body) => ({ method: 'PUT', path: '/api/books/config', body });

const numberKeys = ['defaultsVersion', 'weeklyDay', 'weeklyHour', 'watchMinRating', 'maxWatchTargets', 'newReleaseLookbackDays', 'newReleaseLookaheadDays', 'suggestionCount'];
const configRequests = [
  get('/config'), ...['{', 'null', '[]', '5', '{}'].map(rawConfig), ...numberKeys.flatMap((key) => [-1, 1.5, 400, 1e20, -1e20, '5', null].map((value) => config({ [key]: value }))),
  config({ enabled: 1 }), config({ rakutenApplicationId: 5 }), config({ rakutenApplicationId: null }), config({ rakutenApplicationId: 'x'.repeat(121) }), rawConfig({ ...goodConfig, sources: 5 }), rawConfig({ ...goodConfig, sources: undefined }), config({}, { ndl: 'x', openbd: undefined }),
  config({ rakutenApplicationId: ' abcdefgh ', defaultsVersion: 0, extra: 1 }), get('/config'), config({ rakutenApplicationId: '••••efgh' }), get('/config'), config({ rakutenApplicationId: ' ' }), get('/config'), config({ rakutenApplicationId: 'ab' }), config({ rakutenApplicationId: '鍵😀' }),
];

const longText = (length) => 'あ'.repeat(length);
const badBooks = [
  {}, { title: null }, { title: ' ' }, { title: longText(301) }, { title: '😀'.repeat(300) }, { title: 'x', isbn13: 5 }, { title: 'x', isbn13: 'x'.repeat(21), asin: 'x'.repeat(21), publisher: longText(121), series: longText(201), publishedOn: 'x'.repeat(21), readOn: 'x'.repeat(21), review: longText(4001) },
  { title: 'x', authors: null }, { title: 'x', authors: 'a' }, { title: 'x', authors: ['', longText(121), 5, null, 'ok'], tags: [' ', longText(41)] }, { title: 'x', authors: Array(21).fill('a'), tags: Array(21).fill('') }, ...[0, 6, 1.5, 1e20, '5', true].map((rating) => ({ title: 'x', rating })),
  ...['', 'foo', 5, 'ftp://x/', 'http://u:p@x/', 'http://u@x/', `https://x/${'a'.repeat(500)}`, `foo${'a'.repeat(500)}`, 'javascript:alert(1)', 'http:// x'].map((coverUrl) => ({ title: 'x', coverUrl })), { title: 'x', source: 'other' }, { title: 'x', source: null }, [], 5, '{',
];
const goodBooks = [
  { title: ' 本 1 ' }, { title: '本 2', isbn13: '4-06-123456-0', asin: ' B01 ', authors: [' 山田 太郎 ', '田中'], publisher: ' 版元 ', series: 'シリーズ', publishedOn: '2026-1', rating: 5, review: ' 感想 "引用"\n二行目 ', tags: ['SF', '名作'], readOn: '2026-01-02', coverUrl: ' https://x.test/a\tb ', source: 'openbd', extra: 1 },
  { title: '本 3', isbn13: null, asin: '', authors: [], publisher: '', series: '', publishedOn: null, rating: null, review: '', tags: [], readOn: '', coverUrl: null, source: 'import' }, { title: '本 4', isbn13: 'x', rating: 1, readOn: '2025-01-01', tags: ['100%', 'a_b'], coverUrl: 'HTTP://x.test/日本 語' }, { title: '😀 絵文字 5', rating: 4, authors: ['é', 'ﾔﾏﾀﾞ'] },
];
const queries = ['', '?minRating=4', '?minRating=', '?minRating=x', '?minRating=6&limit=0&offset=-1', '?minRating=4.5', '?minRating=0x4', '?minRating=Infinity', '?q=%E6%9C%AC', '?q=+', `?q=${encodeURIComponent(longText(201))}&tag=${'x'.repeat(41)}`, '?q=SF', '?q=%25', '?q=_', '?tag=SF', '?tag=100%25', '?tag=S', '?q=%22', '?q=%E5%BC%95%E7%94%A8', '?limit=2', '?limit=1&offset=1', '?limit=1&limit=3', '?offset=100', '?limit=1001', '?limit=1e2', '?offset=1e20', '?q=a&q=%E6%9C%AC&x=1', '?minRating=1&tag=SF&q=%E7%94%B0'];
const shelfRequests = [
  ...badBooks.map((body) => post('', body)), ...goodBooks.map((body) => post('', body)), refusedAs(409, post('', { title: '同じ ISBN', isbn13: '9784061234567' })), ...queries.map((query) => get(query)),
  ...badBooks.map((body) => patch(1, body)), patch(1, { rating: 3 }), patch(1, { title: ' 直した 題 ', authors: ['a'], tags: ['t'], isbn13: '4061234579', source: 'ndl', coverUrl: null, review: 'x', readOn: '2026', publishedOn: '2027', publisher: 'p', series: 's', asin: 'z' }), patch(1, { isbn13: null, rating: null, series: null }), refusedAs(409, patch(2, { isbn13: '9784061234567' })), ...['0', '-1', 'x', '1.5', '999', '1e20', '%20', '0x1', '1e0', 'config'].flatMap((id) => [patch(id, { rating: 2 }), patch(id, 5)]),
  ...['x', '0', '999', '4', '4'].map((id) => ({ method: 'DELETE', path: `/api/books/${id}` })), get(), { ...get(), headers: { host: 'evil.example' } }, post('', { title: 'x' }, { headers: { host: 'localhost:1', origin: 'https://evil.example' } }), { method: 'PUT', path: '/api/books', body: {} }, get('/1'),
];

const csv = (...rows) => rows.join('\n');
const importRequests = [
  get('/import/state'), ...[{}, 5, '{', { text: '' }, { text: 5, format: 'x' }, { text: 'a', format: null }].map((body) => post('/import', body)), post('/import', { text: '' , format: 'csv' }), post('/import', { text: 'x' }), get('/import/state'),
  post('/import', { text: csv('Title,Author,Read Date,ASIN,ISBN', '取り込み 1,"山田, 太郎",2026/3/4,B01,4061234560', '取り込み 2,,,,', '取り込み 1,,2026/3/3,,', '取り込み 1,,2026/3/5,B02,', '取り込み 2,,2026,B03,') }), get('/import/state'), post('/import', { text: csv('Title,ISBN', '別の題,9784061234567', '😀,x', '!!!,', '???,') }),
  post('/import', { text: '取り込み 1 (別の人)\r\n- 印\r\n==========\r\n新しい（山田; 田中）\r\n- 印\r\n==========\r\n' }), post('/import', { text: 'Title,x\n==\n新しい 2,y', format: 'csv' }), post('/import', { text: '題 (人)\n二行目', format: 'clippings' }), get('/import/state'), get('?limit=1000'),
];

// 題名の中の「g:… n:… a:…」が、Google Books・国会図書館・LLM の返事を選ぶ
const sceneOf = (text, mark) => text.match(new RegExp(`${mark}:([\\w-]+)`))?.[1] ?? 'none';
const reply = (res, status, body, headers = {}) => { res.writeHead(status, { 'content-type': 'application/json; charset=utf-8', ...headers }); res.end(typeof body === 'string' ? body : JSON.stringify(body)); };
const volume = (volumeInfo) => ({ volumeInfo });
const strange = [{}, volume(null), volume({}), volume({ title: '' }), { volumeInfo: { subtitle: '題が無い' } }];
const googleScenes = (title) => ({
  same: { items: [volume({ title: `${title} の解説` }), volume({ title: `${title}!`, authors: ['山田 太郎／著', '田中; 鈴木', ''], publisher: 'G 社', publishedDate: '2026-03', industryIdentifiers: [{ type: 'OTHER', identifier: 'x' }, { type: 'ISBN_10', identifier: '4061234560' }], imageLinks: { smallThumbnail: 'http://s/', thumbnail: 'http://t/http:' }, averageRating: 4.25, ratingsCount: 12, infoLink: 'http://info/' })] },
  unnumbered: { items: [volume({ title: `${title} の解説` }), volume({ title: `${title}!`, authors: ['山田 太郎／著', '田中; 鈴木', ''], publisher: 'G 社', publishedDate: '2026-03', industryIdentifiers: [{ type: 'OTHER', identifier: 'x' }], imageLinks: { smallThumbnail: 'http://s/', thumbnail: 'http://t/http:' }, averageRating: 4.25, ratingsCount: 12, infoLink: 'http://info/' })] },
  longer: { items: [volume({ title: `劇場版${title}` }), volume({ title, subtitle: '副題', publisher: '', imageLinks: { smallThumbnail: 'https://s/' }, publishedDate: 'x' })] }, volumes: { items: [volume({ title: `${title}0` }), volume({ title: `${title} 1` })] }, other: { items: [volume({ title: '別の本' }), volume({ title: '別の本！' }), volume({ title: '!!!' }), ...strange] }, strange: { items: strange }, empty: {}, zero: { items: [] },
  known: { items: [volume({ title, industryIdentifiers: [{ identifier: '9784000000011' }] })] }, bare: { items: [volume({ title, industryIdentifiers: [{ identifier: '9784000000028' }], publisher: 'G 社', imageLinks: { thumbnail: 'https://g/' } })] }, broken: { items: [volume({ title, industryIdentifiers: [{ identifier: '9784000000500' }] })] }, taken: { items: [volume({ title, industryIdentifiers: [{ identifier: '9784061234567' }] })] }, many: { items: Array.from({ length: 60 }, (_, i) => volume({ title: `${title} ${i}`, industryIdentifiers: [{ identifier: `97841${String(i % 55).padStart(8, '0')}` }] })) },
});
const releases = (author) => [[`${author}の新刊`, day(0)], [`${author}の古い本`, day(-61)], [`${author}の幅の初め`, day(-60)], [`${author}の予約`, day(120)], [`${author}の遠い本`, day(121)], ['持っている本 1', day(0)], [`${author} の 新刊!`, day(1)], ['日付の無い本', undefined], ['同じ日の本', day(0)]].map(([title, publishedDate]) => volume({ title, publishedDate, authors: [author.replace(' ', '')], averageRating: 4.5, ratingsCount: 10 }));
const ratings = (author) => [[4, 10], [3.9, 100], [4.25, 9], [4.25, 1234], [4.35, 10], [5, 10.5], ['5', 10], [5, null]].map(([averageRating, ratingsCount], i) => volume({ title: `${author}の評判 ${i}`, authors: [author], averageRating, ratingsCount }));

function google(base) {
  return (req, res) => {
    const { searchParams: query } = new URL(req.url, base);
    const words = query.get('q');
    const author = words.match(/inauthor:"([^"]*)"/)?.[1];
    const title = words.match(/intitle:"([^"]*)"/)?.[1] ?? words;
    const scene = sceneOf(words, 'g');
    if (scene === 'limit') return reply(res, 429, { error: 'だめ' });
    if (scene === 'html') return reply(res, 200, '<html>"だめ"</html>');
    if (scene === 'moved') return reply(res, 302, '', { location: `${base}/google/moved?q=${encodeURIComponent(title)}` });
    if (scene === 'huge') return reply(res, 200, 'x'.repeat(2 * 1024 * 1024 + 1), { 'transfer-encoding': 'chunked' });
    if (scene === 'sjis') return reply(res, 200, Buffer.concat([Buffer.from('{"items":[{"volumeInfo":{"title":"'), Buffer.from([0x96, 0x7b]), Buffer.from('"}}]}')]).toString('latin1'), { 'content-type': 'application/json; charset=latin1' });
    if (query.get('orderBy') === 'newest') return reply(res, 200, { items: scene === 'none' ? releases(author ?? title) : [] });
    if (author && !words.includes('intitle:')) return reply(res, 200, { items: ratings(author) });
    return reply(res, 200, googleScenes(title.split(' 著者名')[0])[scene] ?? { items: [] });
  };
}

const item = (inner) => `<item>${inner}</item>`;
const feed = (inner) => `<?xml version="1.0" encoding="UTF-8"?>\n<rss version="2.0" xmlns:dc="http://purl.org/dc/elements/1.1/" xmlns:dcterms="http://purl.org/dc/terms/" xmlns:dcndl="http://ndl.go.jp/dcndl/terms/" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance"><channel><title>検索</title>${inner}</channel></rss>`;
const ndlScenes = (title) => ({
  same: feed(item(`<title>${title}</title><link>https://ndl/1</link><dc:title>別の題</dc:title><dc:creator>かわぐち, かいじ, 1948-</dc:creator><dc:creator>山田, 太郎／監修</dc:creator><dc:publisher>N 社</dc:publisher><dcndl:seriesTitle>N 叢書</dcndl:seriesTitle><dcterms:issued xsi:type="dcterms:W3CDTF">2026.4</dcterms:issued><dc:identifier xsi:type="dcndl:JPNO">12345678</dc:identifier><dc:identifier xsi:type="dcndl:ISBN">978-4-06-123456-7</dc:identifier>`)),
  volume: feed(item(`<title>${title}</title><dcndl:volume>3</dcndl:volume><dc:date>2026-05</dc:date><dc:identifier>4-06-123457-9</dc:identifier>`) + item(`<title>${title}</title><dcndl:volume xsi:type="x"/><dcterms:issued></dcterms:issued><dc:date>2026</dc:date>`)),
  cdata: feed(item(`<title><![CDATA[ ${title} ]]></title><dc:creator>山田 <![CDATA[ 太郎 ]]> 著</dc:creator><dc:publisher><![CDATA[]]></dc:publisher><link> a &amp; b </link>`) + item('<title><![CDATA[a]]> と <b>太字</b> <![CDATA[ b]]></title><dc:identifier a="1"><![CDATA[9784061234567]]></dc:identifier>')),
  strange: feed(`${item('')}${item('<title/>')}${item('文だけ')}<item/>${item(`<title lang="ja">${title}</title><title>二つめ</title><dc:creator/><dc:creator a="1"/><dc:identifier xsi:type="ISBN">x</dc:identifier><dc:identifier xsi:type="isbn13">4061234560</dc:identifier><dcterms:issued>不明</dcterms:issued><dc:date>2026</dc:date><link href="x"/>`)}`),
  two: feed(item(`<title>${title}</title>`)).replace('</rss>', '<channel><item><title>x</title></item></channel></rss>'), atom: `<feed><item><title>${title}</title></item></feed>`, open: `<rss><channel><item><title>${title}`, unclosed: '<rss><channel><![CDATA[', text: '文だけ', nothing: '', none: feed(''),
});
function ndl(base) {
  return (req, res) => {
    const { searchParams: query } = new URL(req.url, base);
    const words = `${query.get('title') ?? ''} ${query.get('creator') ?? ''}`;
    const scene = sceneOf(words, 'n');
    if (scene === 'fails') return reply(res, 503, 'x');
    const found = query.get('from') ? feed(item(`<title>${(query.get('title') ?? query.get('creator'))} の図書館の新刊</title><dc:creator>${query.get('creator') ?? 'だれか'}</dc:creator><dcterms:issued>${day(-3)}</dcterms:issued>`)) : ndlScenes(query.get('title'))[scene] ?? feed('');
    return reply(res, 200, found, { 'content-type': 'application/xml' });
  };
}

const known = {
  '9784000000011': { isbn: '9784000000011', title: 'openBD の題', volume: '1', series: 'O 叢書', publisher: 'O 社', pubdate: '20260405', cover: 'https://o/cover.jpg', author: '山田太郎／著，田中,鈴木/訳' }, '9784000000028': { isbn: '9784000000028', title: 'x', cover: '', series: '', publisher: '', author: '' }, '9784000000035': { title: 'ISBN が無い' }, '9784000000042': { isbn: '9784000000042', title: '確かめた題', author: '', publisher: 'O 社' },
};
const openbd = (base) => (req, res) => {
  const isbns = new URL(req.url, base).searchParams.get('isbn').split(',');
  if (isbns.includes('9784000000500')) return reply(res, 500, 'x');
  if (isbns.includes('9784000000509')) return reply(res, 200, {});
  return reply(res, 200, isbns.map((isbn) => (known[isbn] ? { summary: known[isbn] } : null)));
};

const rakuten = (base) => (req, res) => {
  const { searchParams: query } = new URL(req.url, base);
  const what = query.get('author') ?? query.get('title') ?? query.get('keyword');
  if (sceneOf(what, 'r') === 'fails') return reply(res, 400, { error: 'wrong_parameter' });
  const newest = query.get('sort') === '-releaseDate';
  const Items = [{ Item: { title: `${what}の楽天 1`, subTitle: '副題', seriesName: 'R 叢書', author: `${what}/田中／鈴木`, publisherName: 'R 社', salesDate: newest ? day(5).replace(/-(\d\d)-(\d\d)/, '年$1月$2日') : '2026年09月上旬', isbn: '4000000019', itemUrl: 'https://r/1', largeImageUrl: '', mediumImageUrl: 'https://r/m.jpg?_ex=1', reviewAverage: '4.55', reviewCount: 7 } }, { Item: {} }, {},
    { Item: { title: `${what}の楽天 2`, author: what, salesDate: day(3), reviewAverage: '0.0', reviewCount: '5' } }, { Item: { title: '本 1', reviewAverage: 'x' } }, ...Array.from({ length: 25 }, (_, i) => ({ Item: { title: `${what}の並び ${i}`, author: what } }))];
  return reply(res, 200, { Items: Items.slice(0, Number(query.get('hits'))) });
};

function answerOf(prompt) {
  if (!prompt.includes('書誌データベースの司書')) return `前置き\n\`\`\`json\n${JSON.stringify(prompt.includes('失敗する本') ? [...proposals, { title: '薦める g:limit n:fails' }] : proposals)}\n\`\`\``;
  const title = prompt.match(/^タイトル: (.*)$/m)[1];
  const scenes = { ok: { title: ` ${title} `, authors: ['山田 太郎／著'], isbn13: null, publisher: '間違い', publishedOn: '2026' }, isbn: { title: '違う題', authors: ['推定'], isbn13: '978-4-00-000001-1' }, empty: { title, authors: [], isbn13: '9784000000042' }, lost: { title, authors: ['推定'], isbn13: '9784999999999' }, broken: { title, authors: ['推定'], isbn13: '9784000000500' }, object: { title, authors: ['推定'], isbn13: '9784000000509' }, nobody: { title, authors: [] } };
  return JSON.stringify(scenes[sceneOf(title, 'a')] ?? null);
}
const proposals = [{ title: '薦める g:same', author: '山田', reason: '理由 1' }, { title: '薦める g:longer', author: '', reason: '' }, { title: '薦める g:other n:same', author: '田中' }, { title: '架空 g:other' }, { title: '本 1 g:same' }, { title: '!!!' }, null, { title: '薦める g:known', reason: '長'.repeat(300) }, { title: '薦める g:limit n:volume' }, { title: '薦める g:html n:same2' }];

const lookup = (query, author) => post('/lookup', { query, author });
const lookupRequests = [
  ...[{}, 5, '{', { query: '' }, { query: ' ' }, { query: 5 }, { query: 'x', author: '' }, { query: 'x', author: null }, { query: longText(201) }, { query: 'x', author: longText(121) }].map((body) => post('/lookup', body)),
  ...['same', 'longer', 'volumes', 'other', 'strange', 'empty', 'zero', 'known', 'bare', 'broken', 'many', 'moved', 'limit', 'html', 'huge', 'sjis'].map((scene) => lookup(` 本 1 g:${scene} n:none a:none`)), ...['same', 'volume', 'cdata', 'strange', 'two', 'atom', 'open', 'unclosed', 'text', 'nothing', 'fails', 'none'].map((scene) => lookup(`本 g:empty n:${scene}`, '著者名 & "引用"')),
  ...['ok', 'isbn', 'empty', 'lost', 'broken', 'object', 'nobody', 'none'].map((scene) => lookup(`本 g:limit n:fails a:${scene}`, '著者名')), lookup('🙂 g:same +*~()\'!-._%&'), lookup('!!! g:same'), lookup('g:same', ' 著者名 '),
];

const releaseError = /((?:google|rakuten|openbd|llm|ndl)[\w-]* failed: )(?!HTTP|all |response|redirect|URL|CDATA)(?:\\.|[^"\\])*/g;
const hideReasons = (json) => json.replace(releaseError, '$1<理由>');
const check = post('/new-releases/check', undefined, { rewrite: hideReasons, patience: 60_000 });
const refresh = post('/suggestions/refresh', undefined, { rewrite: hideReasons });
const weekly = post('/run-weekly', undefined);

function booksIn(db) {
  const insert = db.prepare(`INSERT INTO books (isbn13, title, title_key, authors_json, publisher, series, rating, review, tags_json, read_on, cover_url, source, created_at, updated_at) VALUES (@isbn13, @title, @key, @authors, @publisher, @series, @rating, @review, @tags, @read_on, @cover_url, 'manual', @at, @at)`);
  return (more) => insert.run({ isbn13: null, key: more.title, authors: '[]', publisher: null, series: null, rating: null, review: null, tags: '[]', read_on: null, cover_url: null, at: '2026-01-02T03:04:05.678Z', ...more });
}

/** 新刊と薦める本の土台になる本棚 */
export function seedShelf(db) {
  const add = booksIn(db);
  add({ title: '持っている本 1', key: '持っている本1', authors: '["山田 太郎","田中"]', rating: 5, tags: '["SF","名作"]', review: '長い\n感想 '.repeat(20), series: '持っている叢書' });
  add({ title: '持っている本 2', key: '持っている本2', authors: '["山田 太郎","あ","  "]', rating: 4, tags: '["SF",5]', review: '', read_on: '2026-01-02' });
  add({ title: 'よくわかる指標 3', key: 'よくわかる指標3', authors: '["鈴木"]', rating: 4, series: null, tags: '["歴史"]' });
  add({ title: 'シリーズの無い本 4', key: 'シリーズの無い本4', authors: '壊れた', rating: 4, series: '', tags: '{"a":1}' });
  add({ title: '評価の低い本 5', key: '評価の低い本5', authors: '["低い"]', rating: 3 });
  add({ title: '評価の無い本', key: '評価の無い本', authors: '["Alice","bob"]', tags: '["x"]' });
}

/** 偽の書誌の相手と LLM を立てる。画面の領域 (ui-books) も使う */
export async function makingSetup(requests, seed) {
  const outside = await startOutside((base) => ({
    '/google/books/v1/volumes': google(base), '/google/moved': (req, res) => reply(res, 200, googleScenes(new URL(req.url, base).searchParams.get('q')).same), '/ndl/api/opensearch': ndl(base), '/openbd/v1/get': openbd(base), '/rakuten/services/api/BooksBook/Search/20170404': rakuten(base),
  }), { headers: ['host', 'user-agent', 'accept', 'accept-language', 'accept-encoding'] });
  if (!outside) {
    console.log('note books: 偽の Web サーバの番地がこの端末に無いので、書誌の相手を使うものは比べていない (lib/outside.mjs)');
    return { requests: [], stop: async () => {} };
  }
  const api = await startFakeApi({ replyTo: answerOf });
  const llm = Object.fromEntries(['book_bib_lookup', 'book_suggest'].map((task) => [`llm.${task}.provider`, 'gamma']));
  return {
    requests,
    seed: (db) => { saveSettings(db, { ...llm, 'llm.gamma.base_url': `${api.base}/custom/v1` }); seed(db); },
    env: { MEMORIA_GOOGLE_BOOKS_BASE: `${outside.base}/google`, MEMORIA_NDL_SEARCH_BASE: `${outside.base}/ndl`, MEMORIA_OPENBD_BASE: `${outside.base}/openbd`, MEMORIA_RAKUTEN_BOOKS_BASE: `${outside.base}/rakuten` },
    check: () => [...outside.check(), ...api.unpaired()],
    stop: async () => { api.close(); await outside.stop(); },
  };
}

// 同じ ISBN の本がもうあるとき、Node 版は失敗し、C++ 版は ISBN だけを入れない。ここでは、相手の返す ISBN が重ならないものだけを比べる
const enrichScenes = ['g:unnumbered', 'g:bare', 'g:broken', 'g:other', 'g:limit n:fails a:isbn', 'g:limit n:fails a:none', 'g:empty n:volume', 'g:known', 'g:limit n:fails a:ok'];
export function seedEnriching(db) {
  const add = booksIn(db);
  enrichScenes.forEach((scene, i) => add({ title: `埋める ${scene}`, key: `x${i}`, at: `2026-01-${String(20 - i).padStart(2, '0')}T00:00:00.000Z` }));
  add({ title: '一部だけ g:unnumbered', authors: '["もとの著者"]', publisher: 'もとの社', cover_url: '' });
  add({ title: 'ISBN のある本 g:unnumbered', isbn13: '9784061234567' });
  for (let i = 0; i < 12; i += 1) add({ title: `後ろの本 ${i} g:other`, at: '2026-02-01T00:00:00.000Z' });
}
// 2 回目の順は、1 回目に見た時刻が同じミリ秒に入るかで変わる
const byId = (json) => {
  const { result } = JSON.parse(json);
  return JSON.stringify({ ...result, results: result.results.sort((a, b) => a.id - b.id) });
};
const enriching = () => makingSetup([
  ...['x', '0', '999'].map((id) => post(`/${id}/enrich`)), post('/11/enrich'), post('/12/enrich'), post('/11/enrich'), post('/enrich-missing'), post('/enrich-missing', undefined, { rewrite: byId }), get('?limit=1000'), post('/3/enrich'), config({}, { googleBooks: false, openbd: false }), post('/24/enrich'), config({}, { googleBooks: false, ndl: false }), post('/23/enrich'),
], seedEnriching);

const making = () => makingSetup([
  get('/new-releases'), get('/suggestions'), config({}, { rakuten: false }), check, check, get('/new-releases'), refresh, refresh, get('/suggestions'), config({}), check, refresh, get('/new-releases'), get('/suggestions'),
  ...['/new-releases', '/suggestions'].flatMap((path) => ['x', '0', '999', '1', '25', '27', '27'].map((id) => post(`${path}/${id}/dismiss`))), get('/new-releases'), get('/suggestions'), refresh, config({ maxWatchTargets: 2, suggestionCount: 3 }, { openbd: false }), get('/new-releases'), refresh, weekly,
  post('', { title: '失敗する本 1', authors: ['g:limit n:fails r:fails'], rating: 5, tags: ['r:fails'] }), post('', { title: '失敗する本 2', authors: ['g:limit n:fails r:fails'], rating: 5 }), patch(1, { rating: 1 }), patch(2, { rating: 1 }), patch(3, { rating: null }), config({ watchMinRating: 5 }), check, refresh, weekly, config({}, { googleBooks: false, ndl: false }), refresh, config({ watchMinRating: 5 }, { googleBooks: false, ndl: false }), refresh, get('/suggestions'),
  config({ enabled: false }, { googleBooks: false, ndl: false, rakuten: false, openbd: false }), check, refresh, weekly, get('/suggestions'),
], seedShelf);

const withoutLlm = () => makingSetup([refresh, get('/suggestions'), weekly, lookup('本 g:limit n:fails', 'だれか'), config({}, { googleBooks: false }), refresh], (db) => { seedShelf(db); saveSettings(db, NO_CLAUDE); db.exec("DELETE FROM app_settings WHERE key LIKE 'llm.book_%'"); });
const emptyShelf = () => makingSetup([get(), get('/new-releases'), check, refresh, weekly], () => {});
const brokenSettings = (db) => { saveSettings(db, { 'books.config': '{"enabled":true}', 'books.import_state': '{"lastImportedOn":5,"lastImportedCount":"3","lastReminderOn":"2026-01-02","x":1}' }); };

export const requests = [...configRequests, ...shelfRequests];
export const variants = [
  { name: 'import', requests: importRequests },
  { name: 'broken-settings', seed: brokenSettings, requests: [get('/config'), get('/import/state'), post('/import', { text: 'Title\n本' }), get('/import/state')] },
  { name: 'old-settings', seed: (db) => saveSettings(db, { 'books.config': JSON.stringify({ ...goodConfig, rakutenApplicationId: undefined }), 'books.import_state': 'null' }), requests: [get('/config'), get('/import/state'), config({}), get('/config')] },
  { name: 'lookup', setup: () => makingSetup(lookupRequests, () => {}) },
  { name: 'enrich', setup: enriching },
  { name: 'making', setup: making },
  { name: 'making-utc', setup: making, env: { TZ: 'UTC' } },
  { name: 'without-llm', setup: withoutLlm },
  { name: 'empty', setup: emptyShelf },
];
