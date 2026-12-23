// RSS: 偽の Web サーバのフィードを登録・取り直し、記事の行・採点と要約とまとめの依頼文・外へ届く要求を比べる。
// 採点の返事は、記事の題名に書いた印で決める (lib/fake-llm-api.mjs)
import { gzipSync } from 'node:zlib';

import { ECHO_CLAUDE, NO_CLAUDE, replyMark, saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';
import { startOutside } from '../lib/outside.mjs';

const NOW = Date.now(); // 2 つの本体に同じフィードを返す
const hoursAgo = (hours) => new Date(NOW - hours * 3_600_000);
const rfc822 = (hours) => hoursAgo(hours).toUTCString().replace('GMT', '+0000');
const item = (title, link, more = '') => `<item><title>${title}</title><link>${link}</link>${more}</item>`;
const channel = (items, head = '<title>フィード</title><link>https://s.test/</link><description>説明 &amp;amp; &lt;b&gt;x&lt;/b&gt;</description>') =>
  `<?xml version="1.0" encoding="UTF-8"?>\r\n<!DOCTYPE rss [<!ENTITY nbsp "x"><!ELEMENT rss ANY>]>\n<rss version="2.0" xmlns:dc="d" xmlns:media="m" xmlns:content="c"><channel>${head}${items.join('\n')}</channel></rss>`;

const judged = (score, matched, reason) => replyMark(JSON.stringify({ score, matched, reason }));
const NEWS = (base) => channel([
  item(`合う記事 ${judged(0.9, ' グラフィックス ', ' 理由 ')}`, `${base}/article?a=1&amp;b=2`, `<guid isPermaLink="false"> g-1 </guid><pubDate>${rfc822(2)}</pubDate><description><![CDATA[<p>概要 <b>太字</b><img alt='x' src='https://i.test/a.png'> &amp;amp; ${'長'.repeat(400)}</p>]]></description><dc:creator>書いた &amp; 人</dc:creator>`),
  item(`重みで下がる ${judged(0.8, '低い', '')}`, `${base}/plain-text`, `<dc:date>${hoursAgo(3).toISOString()}</dc:date><media:thumbnail url="https://i.test/t.png"/><enclosure url="ftp://x"/>`),
  item(`点が文字 ${judged('0.75', null, 5)}`, `${base}/404`, '<description>&lt;p&gt;概要だけ&lt;/p&gt;</description>'),
  item(`点が大きい ${judged(7, 'グラフィックス', 'あ'.repeat(300))}`, 'ftp://x.test/'),
  item(`点が無い ${judged(null, 'どれでもない', 'x')}`, 'https://s.test/null'), item(`点が読めない ${judged('高い', 'x', 'x')}`, 'https://s.test/nan'), item('返事が空', 'https://s.test/empty'),
  item(`囲みつき ${replyMark('```json\n{"score":0.4,"matched":"","reason":"囲み"}\n```')}`, 'https://s.test/fence'), item(`壊れた返事 ${replyMark('{score: 1}')}`, 'https://s.test/broken'),
  item('同じ番号', 'https://s.test/dup', '<guid>g-1</guid>'), item('リンクが 2 つ', 'https://s.test/two', '<atom:link href="x"/>'), '<item></item>', '<item x="1"/>', item('', ''),
]);
const ATOM = `<feed xmlns="http://www.w3.org/2005/Atom"><title type="html">Atom &lt;i&gt;題&lt;/i&gt;</title><subtitle>副題</subtitle><link rel="self" href="https://a.test/self"/><link href=" https://a.test/ "/>
<entry><id>tag:a,1</id><title>記事</title><link rel="edit" href="https://a.test/edit"/><link rel="alternate" href="https://a.test/1?x&amp;y"/><updated>2026-01-02T03:04:05+09:00</updated><author><name>名前</name></author><author><name>2 人目</name></author><content type="html">&lt;img src="https://i.test/x.png"&gt;本文</content></entry>
<entry><title/><link href="https://a.test/2"/><published>Jan 5, 2026 3:04 PM GMT</published><summary>${'あ'.repeat(399)}😀続き</summary></entry><entry><id>${'長'.repeat(399)}😀い番号</id></entry></feed>`;
const RDF = '<rdf:RDF xmlns:rdf="r"><channel rdf:about="x"><title>はてな</title><link>https://r.test/</link></channel><item rdf:about="1"><title>一つ</title><link>https://r.test/1</link><dc:date>2026-01-02T03:04:05Z</dc:date><content:encoded><![CDATA[<p>中身</p>]]></content:encoded></item></rdf:RDF>';
const TRENDS = channel([
  item('急上昇', 'https://trends.test/', '<ht:approx_traffic> 20000+ </ht:approx_traffic><pubDate>Fri, 02 Jan 2026 03:04:05 -0700</pubDate><ht:picture>https://i.test/p</ht:picture><ht:news_item><ht:news_item_title>関連 &#39;1&#39;</ht:news_item_title><ht:news_item_url>https://n.test/?a&amp;b</ht:news_item_url><ht:news_item_source>新聞</ht:news_item_source></ht:news_item><ht:news_item><ht:news_item_title>2</ht:news_item_title></ht:news_item>'),
  '<item><title>検索 &amp; 日本語</title><ht:approx_traffic>5</ht:approx_traffic></item>',
]);
const SITE = `<!doctype html><html><head><title>サイト</title><LINK REL=alternate TYPE='application/rss+xml' href="/rss.xml" title=" 題 "><link rel="alternate" type="application/atom+xml" href="atom.xml?a&amp;b"><link rel="alternate" type="application/rss+xml" href="/rss.xml">
<linkx rel="alternate" type="application/rss+xml" href="/no"><link rel="stylesheet" type="application/rss+xml" href="/no"><link rel="alternate" type="text/html" href="/no"><link rel="alternate" type="application/rss+xml"><link rel="alternate" type="application/rss+xml" href="https://b.hatena.ne.jp/x" title=""><link rel="alternate" type="application/rss+xml" href="http://[bad/">
</head><body>${'x'.repeat(600)}<rss></body></html>`;
const ARTICLE = `<html><head><title>t</title></head><body class="a"><nav>案内</nav><HEADER>頭</header><script>var x = "</nav>";</script><p>本文&nbsp;${'記事の中身。'.repeat(40)} &lt;p&gt; &amp;amp; ${replyMark('```\n要約の文です。\n```')}</p><footer>足</footer><style>閉じない ${'続き😀'.repeat(2000)}</body>外`;

const send = (body, type = 'application/rss+xml', status = 200, headers = {}) => (req, res) => { res.writeHead(status, { 'content-type': type, ...headers }); res.end(body); };
const moved = (location, status = 302) => (req, res) => { res.writeHead(status, location === undefined ? {} : { location }); res.end(); };
const pages = (base) => ({
  '/news.xml': (req, res) => send(NEWS(base), 'application/rss+xml', 200, { etag: '"v1"', 'last-modified': 'Fri, 02 Jan 2026 00:00:00 GMT' })(req, res),
  '/atom.xml': send(ATOM), '/hatena.rdf': send(RDF, 'text/xml'), '/trends': send(TRENDS), '/site': send(SITE, 'text/html'), '/dir/': send(SITE, 'text/html'),
  '/shift-jis.xml': send(Buffer.concat([Buffer.from('<?xml version="1.0" encoding="Shift_JIS"?><rss><channel><title>'), Buffer.from([0x93, 0xfa, 0x96, 0x7b]), Buffer.from('</title><item><title>x</title></item></channel></rss>')]), 'text/xml; charset=Shift_JIS'),
  '/bom.xml': send(`\ufeff${channel([item('印つき', 'https://s.test/bom')])}`), '/gzip.xml': send(gzipSync(ATOM), 'text/xml', 200, { 'content-encoding': 'gzip' }),
  '/html': send('<html><body>フィードではない</body></html>', 'text/html'), '/empty.xml': send(''), '/open.xml': send('<rss><channel><item><title>閉じない'), '/deep.xml': send('<a>'.repeat(150)), '/comment.xml': send('<rss><!-- 閉じない'),
  '/entity.xml': send('<!DOCTYPE rss [<!ENTITY x SYSTEM "file:///etc/passwd">]><rss><channel><title>&x;</title></channel></rss>'), '/code-point.xml': send(channel([item('&#x110000;', 'x')])),
  '/large.xml': send(Buffer.alloc(5 * 1024 * 1024 + 1, ' ')), '/failed': send('x', 'text/plain', 503), '/no-content': (req, res) => { res.writeHead(204); res.end(); }, '/not-modified': (req, res) => { res.writeHead(304); res.end(); },
  '/moved': moved('/news.xml#x', 301), '/moved-nowhere': moved(undefined), '/moved-private': moved('http://127.0.0.1:9/'), '/moved-bad': moved('http://[bad/'), '/loop': moved('loop'),
  '/article': send(ARTICLE, 'text/html; charset=utf-8'), '/plain-text': send('x', 'text/plain'),
});

const post = (path, body, more = {}) => ({ method: 'POST', path, body, ...more });
const patch = (path, body) => ({ method: 'PATCH', path, body });
const get = (...paths) => paths.map((path) => ({ path: encodeURI(path) }));
const remove = (path) => ({ method: 'DELETE', path });
// 大きすぎたときの文だけが違う (Node 版は全部受け取ってから、その大きさを書く)
const maskSize = (text) => text.replace(/feed too large \([^)]*\)/g, 'feed too large');
const fixRow = (_table, row) => JSON.parse(maskSize(JSON.stringify(row)));
const allFetched = { path: '/api/rss/feeds', note: '全部取り終わるまで待つ', until: ({ items }) => items.every((feed) => feed.last_status), rewrite: maskSize };
const allScored = { path: '/api/rss/articles?limit=200', note: '全部採点し終わるまで待つ', until: ({ items }) => items.length > 0 && items.every((article) => article.ai_status !== 'pending') };

const SCORED_BY_API = { 'llm.rss_score.provider': 'gamma', 'llm.rss_summarize.provider': 'gamma', 'llm.rss_digest.provider': 'gamma' };
const INTERESTS = `INSERT INTO rss_interests (id, label, prompt, weight, enabled, created_at) VALUES
  (1, 'グラフィックス', '描画の話', 1.5, 1, '2026-01-01 00:00:00'), (2, '低い', 'x', 0.25, 1, '2026-01-02 00:00:00'), (3, '使わない', 'y', 1, 0, '2026-01-03 00:00:00')`;

/** 偽の相手を両方立てる。make(偽のサーバの番地) は、始めの行と要求を返す。 */
async function setupWith(settings, make) {
  const api = await startFakeApi();
  const outside = await startOutside(pages);
  if (!outside) console.log('note rss: 偽の Web サーバの番地がこの端末に無いので、フィードの取得は比べていない (lib/outside.mjs)');
  const { rows = '', requests } = make(outside?.base ?? 'http://127.0.0.1:9', Boolean(outside));
  return {
    requests, fixRow,
    seed: (db) => {
      saveSettings(db, { ...settings, 'llm.gamma.base_url': `${api.base}/scripted/v1` });
      if (rows) db.exec(rows);
    },
    check: () => [...api.unpaired(), ...(outside?.check() ?? [])],
    stop: async () => { api.close(); await outside?.stop(); },
  };
}

const BAD_URLS = [undefined, '', ' ', 5, null, 'x', 'ftp://a.test/', 'http://', 'http://127.0.0.1/', 'http://user:pass@10.0.0.1/', 'http://[::1]/', 'http://no-such-host.invalid/'];
const REGISTERED = ['/news.xml', '/atom.xml', '/hatena.rdf', '/trends', '/shift-jis.xml', '/bom.xml', '/moved', '/open.xml'];
// 記事の取れないものは、待たずに続けて登録する (記事が取れると、Node 版は同じ記事を重ねて採点することがある)
const FAILING = ['/gzip.xml', '/html', '/empty.xml', '/deep.xml', '/comment.xml', '/entity.xml', '/code-point.xml', '/large.xml', '/failed', '/no-content', '/not-modified', '/moved-nowhere', '/moved-private', '/moved-bad', '/loop', '/nothing'];

const reading = (base) => [
  ...BAD_URLS.flatMap((url) => [post('/api/rss/feeds', { url }), post('/api/rss/discover', { url })]), ...['null', '[]', '壊れた', '"x"'].map((body) => post('/api/rss/feeds', body)),
  ...REGISTERED.flatMap((path, index) => [post('/api/rss/feeds', { url: ` ${base}${path} `, category: [' 技術 ', '', 5, 'あ'.repeat(50), undefined, 'x', 'x'][index], kind: ['hatena', 'other', undefined, 'google_trends', 'rss', 5, null][index] }), allFetched, allScored]),
  post('/api/rss/feeds', { url: `${base}/news.xml` }), ...FAILING.map((path) => post('/api/rss/feeds', { url: `${base}${path}` })), post('/api/rss/feeds', { url: `${base.replace('http://', 'http://user:pass@')}/news.xml` }), allFetched,
  ...['/site', '/dir/', '/news.xml', '/atom.xml', '/html', '/failed', '/loop'].map((path) => post('/api/rss/discover', { url: base + path })),
  post('/api/rss/feeds/1/refresh'), post('/api/rss/feeds/8/refresh'), post('/api/rss/feeds/999/refresh'), post('/api/rss/feeds/x/refresh'),
];
const LISTS = get('', '?sort=score', '?sort=score&limit=3&offset=2', '?feed_id=1', '?feed_id=x', '?feed_id=0', '?category=技術', '?category=', '?kind=hatena&unread=1', '?min_score=0.5', '?min_score=x', '?unread=true', '?starred=1', '?limit=0', '?limit=-5', '?limit=999', '?limit=1.5', '?limit=x', '?offset=-1')
  .map(({ path }) => ({ path: `/api/rss/articles${path}` }));
const EDITS = [
  patch('/api/rss/feeds/1', { enabled: false, category: '', title: '題'.repeat(300) }), patch('/api/rss/feeds/1', { enabled: 1, category: 5, title: null }), patch('/api/rss/feeds/2', 'null'), patch('/api/rss/feeds/999', {}), patch('/api/rss/feeds/x', {}),
  ...[{}, { read: false }, { read: 'x' }, 'null', { read: true }].map((body) => post('/api/rss/articles/1/read', body)), post('/api/rss/articles/999/read'), post('/api/rss/articles/x/read'),
  ...[undefined, undefined, { starred: true }, { starred: true }, { starred: 0 }].map((body) => post('/api/rss/articles/2/star', body)), post('/api/rss/articles/999/star'),
  { path: '/api/rss/articles?starred=1' }, { path: '/api/rss/articles?unread=1&limit=2' },
  post('/api/rss/articles/1/score'), post('/api/rss/articles/999/score'), ...[1, 2, 3, 4, 999].map((id) => post(`/api/rss/articles/${id}/summarize`)),
  remove('/api/rss/feeds/3'), remove('/api/rss/feeds/3'), remove('/api/rss/feeds/x'), { ...allFetched },
];
const SETTINGS = [
  ...get('/api/rss/settings'), ...['null', '0', '""', 'false', '[]', '"x"', {}, { enabled: false, auto_score: 'x', notify_enabled: true, auto_summarize: true }, { poll_interval_minutes: 7.5, min_score_notify: 1.5 }, { poll_interval_minutes: null, min_score_notify: '-1' },
    { poll_interval_minutes: 'x', min_score_notify: 0.333 }, { poll_interval_minutes: true }].map((body) => patch('/api/rss/settings', body)), ...get('/api/rss/settings'),
];
const INTEREST_EDITS = [
  ...get('/api/rss/interests'), ...[{}, { label: ' ', prompt: 'x' }, { label: 5, prompt: 'x' }, { label: ' 新しい ', prompt: ' 説明 ' }, { label: 'x'.repeat(100), prompt: 'y'.repeat(1100), weight: '2' }, { label: 'a', prompt: 'b', weight: null }, { label: 'a', prompt: 'b', weight: 'x' }].map((body) => post('/api/rss/interests', body)),
  patch('/api/rss/interests/1', { label: ' 直した ', prompt: 5, weight: 0.5, enabled: false }), patch('/api/rss/interests/2', { weight: null, enabled: 0 }), patch('/api/rss/interests/999', { label: 'x' }), patch('/api/rss/interests/x', {}), remove('/api/rss/interests/2'), remove('/api/rss/interests/2'), remove('/api/rss/interests/x'),
];

export const notices = true;
export const setup = () => setupWith(SCORED_BY_API, (base, isReachable) => ({
  rows: INTERESTS,
  requests: isReachable
    ? [...get('/api/rss/presets', '/api/rss/digest'), post('/api/rss/digest'), post('/api/rss/discord-post'), ...reading(base), ...LISTS, ...EDITS, post('/api/rss/digest'), ...get('/api/rss/digest'), post('/api/rss/refresh', undefined, { note: '新しい記事は無い' }), ...SETTINGS, ...INTEREST_EDITS]
    : [...get('/api/rss/presets', '/api/rss/digest', '/api/rss/feeds'), post('/api/rss/digest'), ...SETTINGS, ...INTEREST_EDITS],
}));

const feedRow = (base, path, more = '') => `INSERT INTO rss_feeds (url, title, site_url${more && ', enabled'}) VALUES ('${base}${path}', '前の題名', '前のサイト'${more});`;
const oldArticle = (id, title, more) => `INSERT INTO rss_articles (id, feed_id, guid, url, title, ${Object.keys(more).join(', ')}) VALUES (${id}, 1, 'old-${id}', 'x', '${title}', ${Object.values(more).map((value) => (typeof value === 'string' ? `'${value}'` : value)).join(', ')});`;
const digestOf = (reply) => ({
  settings: SCORED_BY_API,
  make: (base) => ({ rows: feedRow(base, '/x') + oldArticle(1, replyMark(reply), { fetched_at: hoursAgo(1).toISOString() }), requests: [post('/api/rss/digest'), post('/api/rss/digest'), ...get('/api/rss/digest')] }),
});

const VARIANTS = {
  'no-interests': { settings: SCORED_BY_API, make: (base) => ({ requests: [post('/api/rss/feeds', { url: `${base}/news.xml` }), allScored, post('/api/rss/rescore'), allScored, post('/api/rss/articles/1/score'), post('/api/rss/digest')] }) },
  // 取り直しの 1 回で、採点・要約・知らせまで進む
  round: {
    settings: { ...SCORED_BY_API, 'rss.auto_summarize': '1', 'rss.notify_enabled': 'true', 'rss.min_score_notify': '0.1' },
    make: (base) => ({ rows: `${INTERESTS}; ${feedRow(base, '/news.xml')} ${feedRow(base, '/failed')} ${feedRow(base, '/atom.xml', ', 0')} ${feedRow('http://no-such-host.invalid', '/')} ${feedRow('http://198.51.100.7:1', '/')}`, requests: [post('/api/rss/refresh'), post('/api/rss/refresh'), ...get('/api/rss/feeds', '/api/rss/articles')] }),
  },
  'no-auto-score': { settings: { ...SCORED_BY_API, 'rss.auto_score': '0', 'rss.poll_interval_minutes': 'x', 'rss.enabled': 'off' }, make: (base) => ({ rows: `${INTERESTS}; ${feedRow(base, '/news.xml')}`, requests: [post('/api/rss/refresh'), post('/api/rss/feeds/1/refresh'), ...get('/api/rss/settings', '/api/rss/articles'), post('/api/rss/rescore'), allScored] }) },
  'claude-args': {
    settings: { ...ECHO_CLAUDE, 'llm.rss_digest.model': 'my-model' },
    make: (base) => ({ rows: `${INTERESTS}; ${feedRow(base, '/x')} ${oldArticle(1, '題名', { summary: '概要', published_at: hoursAgo(2).toISOString() })} ${oldArticle(2, '前', { ai_summary: 'AI の概要', ai_score: 0.875, published_at: hoursAgo(5).toISOString() })} ${oldArticle(3, '古い', { ai_score: 1, published_at: hoursAgo(40).toISOString() })}`,
      requests: [post('/api/rss/articles/1/score'), post('/api/rss/articles/1/summarize'), post('/api/rss/digest')] }),
  },
  'llm-fails': { settings: NO_CLAUDE, make: (base) => ({ rows: `${INTERESTS}; ${feedRow(base, '/x')} ${oldArticle(1, '題名', { published_at: hoursAgo(2).toISOString() })}`, requests: [post('/api/rss/articles/1/score'), post('/api/rss/articles/1/summarize'), post('/api/rss/digest'), ...get('/api/rss/digest')] }) },
  'digest-fenced': digestOf('```markdown\n\n  # まとめ\n\n```\n本文\n```'), 'digest-other-fence': digestOf('```md\n# まとめ```'), 'digest-only-fence': digestOf('```'), 'digest-blank': digestOf(' \n '), 'digest-plain': digestOf('  # まとめ ``` '),
};
export const variants = Object.entries(VARIANTS).map(([name, { settings, make }]) => ({ name, setup: () => setupWith(settings, make) }));
