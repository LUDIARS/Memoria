// 買い物のページから品を拾う所を比べる HTML と、文字をそろえる所 (NFKC) を比べる文字の並び
import { makeRandom } from './lib/samples.mjs';

const source = (more) => ({ id: 's', name: '店', kind: 'online', pageUrl: 'https://shop.test/a/b?c=1', searchUrlTemplate: null, shippingMode: 'page', flatShippingYen: null, enabled: true, ...more });
const SOURCES = [source(), source({ shippingMode: 'free' }), source({ shippingMode: 'in_store', kind: 'flyer' }), source({ shippingMode: 'flat', flatShippingYen: 550 }), source({ flatShippingYen: 5 })];
const ld = (value) => `<script type="application/ld+json">${typeof value === 'string' ? value : JSON.stringify(value)}</script>`;
const product = (more, offer) => ({ '@type': 'Product', name: '無洗米 5kg', url: '/rice', offers: { price: '2980', ...offer }, ...more });

const jsonPages = [
  ld(product()), ld([product({ '@type': ['Thing', 'Product'] }), { '@graph': [product({ name: '麦茶' }, { price: 98.5 })] }]), ld(product({}, { shippingDetails: { shippingRate: { value: '550' } } })), ld(product({}, { shippingDetails: [{ shippingRate: { price: 0 } }] })),
  ld(product({}, { shippingDetails: { shippingRate: '送料 300円' } })), ld(product({}, { shippingDetails: { shippingRate: { value: -1 } } })), ld(product({}, { shippingDetails: { shippingRate: { value: 1.5 } } })), ld(product({}, { shippingDetails: [] })), ld(product({}, { shippingDetails: { shippingRate: [5] } })),
  ...['1,980円', '￥ 1,980 (税込)', '', ' ', '無料', '0', '-5', '1e3', '100000001', '100000000', 'Infinity', 'NaN', '99.5', '0x10'].map((price) => ld(product({}, { price }))),
  ld(product({}, { price: null, lowPrice: 5, highPrice: 9 })), ld(product({}, { price: undefined, highPrice: '9' })), ld(product({ offers: [{ price: 1, url: 'https://x.test/日本?q=1#f' }, null, 5, 'x', [], { price: 2, url: 5 }, { price: 3, url: 'javascript:x' }, { price: 4, url: 'http://[bad' }, { price: 6, url: '' }] })),
  ld(product({ offers: undefined })), ld(product({ name: 5 })), ld(product({ name: 'x' })), ld(product({ name: ' 😀 ' })), ld(product({ name: 'あ'.repeat(300) })), ld(product({}, { description: '本日 30 ％ 50 % off! セール' })), ld(product({}, { description: 5 })), ld('{"@type":"Product",}'), ld('null'), ld('"Product"'), ld(''), ld('{"@type":"Product","name":"a&amp;b","offers":{"price":5}}'),
  '<script type="application/LD+JSON">{"@type":"Product","name":"大文字","offers":{"price":5}}</script>', '<script type="application/json">{"@type":"Product","name":"違う","offers":{"price":5}}</script>', '<script type=" application/ld+json">{"@type":"Product","name":"空白","offers":{"price":5}}</script>', ld(product()) + ld(product({}, { shippingDetails: { shippingRate: 10 } })) + ld(product({}, { shippingDetails: { shippingRate: 20 } })),
];
const item = (inner, open = '<article class="product">') => `${open}${inner}</article>`;
const elementPages = [
  item('<h3>牛乳 1L</h3><a href="/milk">詳細</a><span class="price">198円</span><b>本日特売</b>'), item('<h3>牛乳</h3>198円'), item('<h3>牛乳</h3><span class="price"></span>198円'), item('<h3>牛乳</h3><span class="price">お問い合わせ</span>198円'), item('<h3 aria-label="札の名前">牛乳</h3><i data-price="5">300 円</i>'), item('<h3 content="">空</h3><h4>次</h4><i itemprop="price" content="1200">x</i>'),
  item('<img alt=" 絵の 名前 " src=x><span class="PriceBox">￥1,234</span>'), item('<img><img alt="二つめ"><span class="PriceBox">¥ 5</span>'), item('<h2></h2><img alt=""><span class="price">5</span>'), item('<a class="link" href="b.html">x</a><a href="c">y</a><h2>名前だ</h2><p class="price">10円</p>', '<div class="item">').replace('</article>', '</div>'),
  '<div class="a-price"><div class="item"><span class="a-offscreen">￥500</span><h2>外の値段の箱</h2></div></div>', '<div class="product-tax price"><div data-asin="1"><b class="floor-tax">700</b><h2>外の税込み</h2></div></div>', '<div class="product-tax"><div class="price"><div data-asin="1"><b class="floor-tax">700</b><h2>別々の箱</h2></div></div></div>',
  '<div data-result-type="items"><div class="SearchResult_SearchResultItem__abc"><p class="ItemTitle_x">ヤフーの品</p><p class="ItemPrice">1,000円</p>送料無料</div><span class="SearchResult_SearchResultItem__abc"><h2>違う要素</h2><p class="price">5円</p></span></div><article><h2>ほかの品</h2><p class="price">9円</p></article>', '<div data-result-type="items"><p><div class="SearchResult_SearchResultItem__abc"><h2>直下でない</h2><p class="price">5円</p></div></p></div>',
  '<ul><li><a href="/1">りんご 100円</a></li><li><a href="/2">みかん</a> ￥200</li><li><a>行き先なし</a>300円</li></ul>', '<a href="/x">根のすぐ下 500円</a>', '<p><a href="/1">一つ</a><a href="/2">二つ</a>5円</p>',
  '<div itemtype="http://schema.org/Product"><meta itemprop="price" content="1,500"><span itemprop="name">型つき</span><link itemprop="url" href="/typed"></div>', '<div itemtype="x/ProductGroup"><b class="productTitle">部分の一致</b><b class="price">1円</b></div>', '<div class="Item"><h2>大文字の class</h2><b class="price">1円</b></div>', '<ARTICLE><H2>大文字のタグ</H2><B CLASS="price">1円</B><A HREF="/Up">x</A></ARTICLE>',
  item('<h2>&lt;b&gt; &amp;amp; &yen;500</h2>&yen;500'), item(`<h2>${'長い😀'.repeat(100)}</h2><b class="price">5円</b>${'あ '.repeat(1500)}送料無料`), `<div class="product">${'<div class="item"><h2>入れ子</h2><b class="price">5円</b>'.repeat(5)}`, item('').repeat(350) + item('<h2>300 個より後</h2><b class="price">5円</b>'), Array.from({ length: 120 }, (_, i) => item(`<h2>品 ${i}</h2><b class="price">${i + 1}円</b>`)).join(''),
  '<div class="item a-price"><span class="a-offscreen">￥500</span><h2>自分が値段の箱</h2></div>', '<div class="item"><p class="a-price"><span class="a-offscreen">￥500</span>x</p><h2>中の値段の箱</h2></div>', '<div class="item product-tax price"><b class="floor-tax">700</b><h2>自分が税込みの箱</h2></div>',
  '<div class="cart-product__content-txt1 item"><p class="products-slider__tax">12円</p><h3>自分の class は見ない</h3></div>',
];
const texts = ['送料無料', '送料 無料', '配送料無料 対象外', '送料無料の対象外', '送料無料 なし', '無料配送ではない', '送料込', '送料込み 300円', '送料 込み', '送料0円', '送料 0 円', '送料0', '送料: ¥500', '送料：500 円', '配送料は 1,200円', '配送+300', '配送料が,', '送料込み込500', '送料 別', '送料 別 送料 70', '配送 送料80', '配送料\u3000￥\u00a05', '送料無料ではないが無料配送',
  '10%OFF', '130% off', '5 % オフ', '3%', '30%割引', 'タイムセール', 'すーぱーdeal', 'スーパーdeal', 'お買い得な特売', 'ポイントバック クーポン', '１０%OFF'];
const textPages = texts.map((text) => item(`<h2>品の名前</h2><b class="price">1000円</b><p>${text}</p>`));

const PARTS = ['<article>', '</article>', '<div class="item">', '<div class="product price">', '</div>', '<li>', '</li>', '<a href="/p">', '<a class="link" href="q">', '</a>', '<h2>', '</h2>', '<h3 class="title">', '</h3>', '<b class="price">', '<b class="x Price">', '</b>', '<span itemprop="name">', '<i data-asin="1">', '</i>', '<img alt="絵">', '<img alt="">',
  '<meta itemprop="price" content="300">', '<p aria-label="札">', '</p>', '1,980円', '￥', '500', '円', ' ', '\n', '\u3000', '名前', 'ﾊﾟﾝ', 'パン', '送料', '無料', '込み', '対象外', '配送料', ':', '20%', 'OFF', 'セール', '&yen;', '😀', ',', '<!-- 5円 -->', '<script>9円</script>', ld(product({}, { price: 7 })), '<div data-result-type="items"><div class="SearchResult_SearchResultItem__z">', 'data-price'];

const random = makeRandom(20261224);
const mixed = Array.from({ length: 2500 }, () => Array.from({ length: 3 + random.int(30) }, () => random.pick(PARTS)).join(''));
const QUERIES = ['無洗米', '無洗米 5KG', ' ５ｋｇ\u3000無洗米 ', 'パン', 'ﾊﾟﾝ 名前', '', ' ', '無い品', 'か\u3099', 'ＡＢＣ'];
const queryTitles = ['無洗米 5kg', '無 洗 米５Ｋｇ', 'パン', 'ﾊﾟﾝ の 名前', 'ハ\u309aン 名前', 'がっこう', 'ｶﾞ', '㍿ＡＢＣ', 'abc'];

export const shopSamples = [
  ...[...jsonPages, ...elementPages, ...textPages].flatMap((html, index) => [{ html, source: SOURCES[0] }, { html, source: SOURCES[1 + index % 4] }]),
  ...QUERIES.map((query) => ({ html: ld(queryTitles.map((name) => product({ name }))), source: SOURCES[0], query })),
  ...mixed.map((html, index) => ({ html, source: SOURCES[index % SOURCES.length], ...index % 5 === 0 && { query: '名' } })),
];

// 全部の文字を 1 つずつ (間に x を挟む) と、結合文字が 1 つ付いた並び、いくつも付いた並び
const everyChar = Array.from({ length: 0x110000 / 0x400 }, (_, block) => Array.from({ length: 0x400 }, (_, offset) => block * 0x400 + offset).filter((code) => code < 0xd800 || code > 0xdfff).map((code) => String.fromCodePoint(code)).join('x'));
const BASES = [...'かカｶハﾊうワワヽaeAE\u1100\u1161\uac00\uac01漢①ア'];
const MARKS = ['\u3099', '\u309a', 'ﾞ', 'ﾟ', '\u0301', '\u0302', '\u0327', '\u1161', '\u11a8', '\u11a7', ''];
const PILED = [...BASES, 'ệ', 'ǖ', 'ở', '각', 'ᄒ', 'ᅡ', 'ᆫ', 'が', 'ばﾞ', '\u0f71', '\u09c7', '\u09be', '\u0344', 'ﷺ', '㌔', '\u{11099}', '\u{110ba}', ...MARKS,
  '\u0323', '\u0304', '\u031b', '\u0328', '\u0334', '\u0338', '\u0345', '\u0315', '\u05b0', '\u064b', '\u0f72', '\u0f74', '\u302a', '\u{1d165}', '\u{1d16d}', '\u200d', 'x'];
const piled = Array.from({ length: 6000 }, () => Array.from({ length: 2 + random.int(7) }, () => random.pick(PILED)).join(''));
export const formSamples = [...piled, ...everyChar, ...BASES.flatMap((base) => MARKS.map((mark) => `${base}${mark}x`)), 'e\u0302\u0301', '\u0301', ''];
