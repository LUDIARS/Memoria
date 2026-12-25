// 更新の監視: 設定の確かめ方、相手ごとの版の取り方、LLM への依頼文、保存する一覧。相手は偽の Web サーバ (lib/outside.mjs) で、GitHub の API もそこへ向ける
import { ECHO_CLAUDE, NO_CLAUDE, replyMark, saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';
import { startOutside } from '../lib/outside.mjs';

const send = (body, type = 'text/html; charset=utf-8', status = 200, headers = {}) => (req, res) => { res.writeHead(status, { 'content-type': type, ...headers }); res.end(typeof body === 'string' || Buffer.isBuffer(body) ? body : JSON.stringify(body)); };
const json = (body, status) => send(body, 'application/json; charset=utf-8', status);
const release = (tag_name, body, more) => ({ tag_name, name: 'x', html_url: `https://github.com/o/r/releases/tag/${tag_name}`, published_at: '2026-01-02T03:04:05Z', body, draft: false, prerelease: false, ...more });
const summary = (text) => `変更点 ${replyMark(text)}`;
const RELEASES = [
  release('v2.0.0', summary('- まとめ')), release(' v1.9.0 ', summary('```markdown\n- 囲み\n```'), { published_at: null, created_at: '2025-01-01T00:00:00Z' }), release('v1.8.0', '  \n '), release('v1.7.0', null, { published_at: null }),
  release('下書き', 'x', { draft: true }), release('番地なし', 'x', { html_url: '' }), release('', 'x'), release('v1.6.0', summary('長'.repeat(1600))), release('v1.5.0', summary(' \n ')), release('v1.5.0', summary('同じ版')), release('rust-v1.0.0', summary('別の名前')), release('v1.4.0', `${'本'.repeat(12_500)}`),
];
const TAGS = ['v3.0.0', 'V2.5.0', ' v2.4.0 ', '', '日本/語 1', 'v2.3.0-rc1', 'v2.2.0'].map((name) => ({ name }));
const cdata = (html) => `<![CDATA[${html}]]>`;
const rssItem = (title, more) => `<item><title>${title}</title>${more}</item>`;
const RSS = (base) => `<?xml version="1.0"?><rss xmlns:content="c" xmlns:dc="d"><channel><title>x</title>
${rssItem('2026.1.0f1 (LTS)', `<link>${base}/notes/article</link><pubDate>Fri, 02 Jan 2026 03:04:05 +0900</pubDate><description>短い</description><releaseNotesLink> ${base}/notes/plain.md </releaseNotesLink>`)}
${rssItem('6000.0.1 (LTS)', `<link>${base}/notes/article</link><dc:date>2026-01-02T03:04:05Z</dc:date><content:encoded>${cdata('短い<br>文')}</content:encoded>`)}
${rssItem('6000.0.0 (LTS)', `<link>${base}/404</link><pubDate>いつか</pubDate><description>&lt;p&gt;説明&amp;nbsp;あり&lt;/p&gt;</description>`)}
${rssItem('5.6 (LTS)', '<link>ftp://x/</link><description>短くても 4 件目は見に行かない</description>')}
${rssItem(cdata('札 (LTS)'), `<description>${cdata(`<h1>見出し</h1><ul><li>一つ</li><li>二つ</li></ul>\n\n\n\n<BR /><div>${'長い説明。'.repeat(40)}</div>&amp;lt; &quot;&#39; <> < 1 ${replyMark('- 札の要約')}`)}</description>`)}
${rssItem('ほか', '<link>https://x.test/</link>')}${rssItem('', '<link>https://x.test/</link>')}<item>文だけ</item><item></item></channel></rss>`;
const ATOM = `<feed xmlns="http://www.w3.org/2005/Atom"><entry><title type="html">atom-1</title><link rel="self" href="https://a.test/self"/><link rel="alternate" href="https://a.test/1"/><published>2026-01-02T03:04:05+09:00</published><updated>2026-02-02T03:04:05Z</updated><content type="html">${'&lt;p&gt;中身&lt;/p&gt;'.repeat(60)}</content></entry>
<entry><title>atom-2</title><link rel="edit" href="https://a.test/edit"/><updated>2026-01-05</updated><summary>${'あ'.repeat(130)}</summary></entry><entry><title>atom-3</title><link href="https://a.test/3"/><link href="https://a.test/33"/><content>${'い'.repeat(130)}</content></entry><entry><title>atom-4</title><link>https://a.test/text</link></entry><entry><title>atom-5</title></entry></feed>`;
const PAGE = (reply) => `<html><head><title>t</title><script>var a = "<p>";</script><style>p{}</style></head><body><nav>案内</nav><h1>更新履歴</h1>\t \t<p>1.0 ${'変更点。'.repeat(80)}</p>\n\n\n\n<svg><text>絵</text></svg><pre>  整形   済み </pre><footer>足 ${replyMark('[]')}</footer> &amp;amp; ${replyMark(reply)}</body></html>`;
const EXTRACTED = `前置き\n\`\`\`json\n${JSON.stringify([
  { version: ' 1.2 ', url: '/r/1.2?a=日本', publishedAt: ' 2026-01-02 ', body: summary('- 1.2 の要約') }, { version: '1.1', url: 'javascript:1', publishedAt: '', body: 5 }, { version: '1.0', url: null, publishedAt: null, body: ' ' },
  { version: 5 }, null, 'x', [], { version: '0.9', url: 'http://[bad', body: summary('- 0.9') }, { version: 'beta-1', url: 'https://b.test/x' },
])}\n\`\`\`\n後置き`;

const pages = (base) => ({
  '/repos/o/r/releases': json(RELEASES), '/repos/o/none/releases': json([]), '/repos/o/object/releases': json({ message: 'x' }), '/repos/o/null/releases': json([null]), '/repos/o/gone/releases': json({ message: 'Not Found' }, 404), '/repos/o/moved/releases': send('', 'text/html', 301, { location: '/repositories/1/releases?per_page=50' }), '/repositories/1/releases': json([release('v0.1.0', '')]),
  '/repos/o/r.x/tags': json(TAGS), '/repos/o/object/tags': json({}),
  '/raw/v3.0.0/3.0.0.adoc': send(`リリースノート ${replyMark('- v3 の要約')}`, 'text/plain; charset=utf-8'), '/raw/V2.5.0/2.5.0.adoc': send('x', 'text/plain', 500), '/raw/v2.2.0/2.2.0.adoc': send('x'.repeat(1024 * 1024 + 1), 'text/plain', 200, { 'content-length': String(1024 * 1024 + 1) }),
  '/lts.xml': (req, res) => send(RSS(base), 'application/rss+xml')(req, res), '/atom.xml': send(ATOM, 'application/atom+xml'), '/not-feed': send('<a>x</a>', 'text/xml'), '/broken.xml': send('<rss><!-- 閉じない', 'text/xml'), '/empty.xml': send('<rss></rss>', 'text/xml'), '/no-channel.xml': send('<rss version="2"/>', 'text/xml'), '/two-rss.xml': send('<rss>a</rss><rss><channel><item><title>x</title></item></channel></rss>', 'text/xml'),
  '/notes/plain.md': send(` # 2026.1.0f1\n\n${'- 直した。\n'.repeat(30)} <DIV はここ ${replyMark('- 説明のページの要約')}`, 'text/markdown; charset=utf-8'), '/notes/article': send(`<html><body><p>${'記事の中身。'.repeat(30)}</p>${replyMark('- 記事の要約')}</body></html>`), '/404': send('x', 'text/html', 404),
  '/page': send(PAGE(EXTRACTED)), '/page-none': send(PAGE('見つかりません')), '/page-broken': send(PAGE('[{"version": 1.}]')), '/page-short': send('<body>JavaScript を有効にしてください<script>x</script></body>'), '/page-object': send(PAGE('{"version":["a"]}')),
});

const source = (id, kind, url, more) => ({ id, name: `名前 ${id}`, kind, url, notesUrlTemplate: null, includePattern: null, enabled: true, ...more });
const config = (sources, more) => ({ defaultsVersion: 1, enabled: true, refreshHour: 6, versionsPerSource: 5, sources, ...more });
const put = (body, note) => ({ method: 'PUT', path: '/api/release-watch/config', body, note });
const [getConfig, getDigest] = [{ path: '/api/release-watch/config' }, { path: '/api/release-watch/digest' }];
// JSON が読めなかった理由の文は違う
const maskReason = (body) => body.replace(/"error":"(Unexpected|Expected|invalid|JSON)[^"]*"/g, '"error":"<reason>"');
const refresh = (query = '', note = undefined) => ({ method: 'POST', path: `/api/release-watch/refresh${query}`, rewrite: maskReason, note });

const one = (more) => config([source('a', 'rss', 'https://a.test/', more)]);
const values = [-1, 1.5, 24, 0, 10, 11, '7', null, 1e20];
const longText = 'あ'.repeat(81);
/** 設定の間違い。URL として読めないものは、Node 版では 500 になるので、ここでは送らない (単体テストで確かめる)。 */
const badConfigs = [
  null, 5, [], {}, config({}), config([null, 5, [], {}]), ...values.flatMap((value) => [config([], { refreshHour: value }), config([], { versionsPerSource: value }), config([], { defaultsVersion: value })]), config([], { enabled: 1 }),
  ...['', ' ', ' a ', longText, 'a b', 5].flatMap((value) => [one({ id: value }), one({ name: value })]), one({ kind: 'x' }), one({ enabled: 'x' }), one({ enabled: undefined }),
  ...['ftp://a.test/', ' https://a.test/{tag} ', 5, null, undefined, 'HTTPS://A.test/日本'].flatMap((value) => [one({ url: value }), one({ notesUrlTemplate: value })]),
  ...['', ' ', '(', '[a', '^v\\d+$', 'a**', 'x'.repeat(200), 'x'.repeat(201), '('.repeat(201), '😀'.repeat(200), 5, null, undefined, '(?<n>a)(?<n>b)'].map((value) => one({ includePattern: value })),
  ...['https://github.com/o/r', 'https://github.com/o/r/', 'https://github.com/o/r.git', 'https://github.com/o/r.git/', 'https://github.com/o/.git', 'https://github.com/o', 'https://github.com/o/r/x', 'https://github.com//r', 'https://www.github.com/o/r', 'http://github.com/o/r?x#y', 'https://github.com/o/日本', 'https://github.com:444/o/r', 'ftp://github.com/o/r', 'https://GitHub.com/O-1/r_2.x', 'https://github.com/o/r//']
    .map((url) => one({ kind: 'github_tags', url })),
  one({ kind: 'github_releases', name: '' }), one({ kind: 'github_releases', includePattern: '(' }), one({ kind: 'github_releases', enabled: 5 }),
  config([source('a', 'rss', 'https://a.test/'), source(' a ', 'rss', 'https://a.test/')]), config([source('a', 'rss', 'https://a.test/'), source('a', 'rss', 'https://a.test/')], { refreshHour: 'x' }), config([source('a', 'html', 'https://a.test/'), source('a', 'html', 'https://a.test/', { name: '' })]),
  config(Array.from({ length: 41 }, (_, index) => source(`s${index}`, 'rss', 'https://a.test/'))),
];
const settingsRequests = [
  getConfig, getDigest, refresh('?source=nothing'), ...badConfigs.map((body) => put(body)), put('{', '読めない本文'), put({ ...one({ x: 1 }), y: 2, defaultsVersion: undefined }, '知らない項目'), getConfig,
  put(config([])), refresh('', '相手が無い'), refresh('?source='), getDigest, { ...getConfig, headers: { host: 'evil.example' } }, { ...refresh(), headers: { host: 'localhost:1', origin: 'https://evil.example' } }, { path: '/api/release-watch/refresh' },
];

const github = (name, more) => source(name.replace(/\W/g, '-'), 'github_releases', `https://github.com/o/${name}`, more);
function crawling(base) {
  const good = [
    github('r'), github('r', { id: 'only-v', includePattern: '^v\\d+\\.\\d+\\.\\d+$' }), github('r', { id: 'only-rust', includePattern: '^rust-' }), source('tags', 'github_tags', 'https://github.com/o/r.x', { notesUrlTemplate: `${base}/raw/{tag}/{version}.adoc`, includePattern: '^[vV]\\d+\\.\\d+\\.\\d+$' }),
    source('all-tags', 'github_tags', 'https://github.com/o/r.x.git'), source('unity', 'rss', `${base}/lts.xml`, { includePattern: 'LTS' }), source('atom', 'rss', `${base}/atom.xml`), source('page', 'html', `${base}/page`, { includePattern: '^\\d|^beta' }),
  ];
  const broken = [
    github('none'), github('object'), github('null'), github('gone'), github('moved'), source('tags-object', 'github_tags', 'https://github.com/o/object'), source('tags-gone', 'github_tags', 'https://github.com/o/gone'),
    ...['/not-feed', '/broken.xml', '/empty.xml', '/no-channel.xml', '/two-rss.xml', '/404'].map((path) => source(path.replace(/\W/g, '-'), 'rss', base + path)), source('private', 'rss', 'http://127.0.0.1:9/'), source('unknown', 'html', 'http://no-such-host.invalid/'),
    ...['/page-none', '/page-broken', '/page-short', '/page-object', '/404'].map((path) => source(`p${path.replace(/\W/g, '-')}`, 'html', base + path)),
  ];
  return [
    put(config(good, { versionsPerSource: 10 })), refresh(), getDigest, refresh('', '前に要約した版は、もう頼まない'), getDigest,
    put(config([...good.slice(0, 2).map((item, index) => ({ ...item, enabled: index === 1, name: '新しい名前' })), good[5]], { versionsPerSource: 2 })), refresh('?source=unity', '1 つだけ'), refresh('?source=r', '使わない相手'), refresh(), getDigest,
    put(config(broken)), refresh(), getDigest,
    put(config(broken.map((item) => ({ ...item, id: `x${item.id}`.slice(0, 80) })).slice(0, 2).concat(source('r', 'github_releases', 'https://github.com/o/gone')))), refresh('', '前に見つけた版は、失敗しても残す'),
  ];
}

const BY_API = { 'llm.release_extract.provider': 'gamma', 'llm.release_summarize.provider': 'gamma' };
async function setupWith(settings, env, make) {
  const api = await startFakeApi();
  const outside = await startOutside(pages, { headers: ['host', 'user-agent', 'accept', 'accept-language', 'authorization', 'accept-encoding'] });
  if (!outside) console.log('note release-watch: 偽の Web サーバの番地がこの端末に無いので、巡回は比べていない (lib/outside.mjs)');
  return {
    env: { ...env, MEMORIA_GITHUB_SEARCH_GAP_MS: '60000', ...outside && { MEMORIA_GITHUB_API_BASE: outside.base } }, requests: outside ? make(outside.base) : [getConfig],
    seed: (db) => saveSettings(db, { ...settings, 'llm.gamma.base_url': `${api.base}/scripted/v1` }),
    // 開発量の取得は、別の領域 (dev-throughput.mjs) で見る
    check: () => [...api.unpaired(), ...(outside?.check() ?? []).filter((problem) => !problem.includes('/search/commits'))],
    stop: async () => { api.close(); await outside?.stop(); },
  };
}

export const ownSettings = ['release_watch.config'];
export const requests = settingsRequests;
const digest = (more, entry) => JSON.stringify({ date: '2026-01-02', generatedAt: 'x', extra: 1, sources: [{ sourceId: 's', sourceName: 'n', sourceKind: 'rss', url: ' https://a.test/ ', entries: [{ version: 'v', url: 'https://a.test/', publishedAt: null, summaryJa: '', summarizedAt: '', extra: 1, ...entry }], fetchedAt: '', error: null, ...more }] });
const STORED = {
  ok: digest(), json: '{', null: 'null', kind: digest({ sourceKind: 'x' }), url: digest({ url: 'x' }), ftp: digest({ url: 'ftp://x/' }), entries: digest({ entries: Array(11).fill(JSON.parse(digest()).sources[0].entries[0]) }), error: digest({ error: 'x'.repeat(401) }), 'no-error': digest({ error: undefined }),
  version: digest({}, { version: '' }), 'long-version': digest({}, { version: 'x'.repeat(121) }), summary: digest({}, { summaryJa: 'x'.repeat(4001) }), published: digest({}, { publishedAt: 5 }), date: digest().replace('2026-01-02', '2026-1-2'), 'no-date': digest().replace('"2026-01-02"', 'null'),
};
const stored = (value, config = '{"enabled":1}') => ({ ownSettings: ['release_watch.config'], seed: (db) => saveSettings(db, { 'release_watch.latest_digest': value, ...config && { 'release_watch.config': config } }), requests: [getDigest] });
export const variants = [
  { name: 'crawl', setup: () => setupWith(BY_API, { MEMORIA_GITHUB_TOKEN: 'own-token', GITHUB_TOKEN: 'other' }, crawling) },
  { name: 'claude-args', setup: () => setupWith(ECHO_CLAUDE, { GITHUB_TOKEN: 'env-token' }, (base) => [put(config([github('r'), source('page', 'html', `${base}/page`)], { versionsPerSource: 1 })), refresh()]) },
  // C++ 版は、失敗した版を次の巡回でもう一度頼む (Node 版は頼まない)。そこは release_watch_chain_test.cpp で見る
  { name: 'llm-fails', setup: () => setupWith(NO_CLAUDE, { MEMORIA_GITHUB_TOKEN: '' }, (base) => [put(config([github('r'), source('page', 'html', `${base}/page`)])), refresh()]) },
  ...Object.entries(STORED).map(([name, value]) => ({ name: `digest-${name}`, ...stored(value) })),
  { name: 'broken-config', ...stored(digest(), '{"enabled":1}'), requests: [getConfig, refresh(), refresh('?source=s'), getDigest] }, { name: 'unreadable-config', ...stored(digest(), '{'), requests: [getConfig, refresh()] },
];
