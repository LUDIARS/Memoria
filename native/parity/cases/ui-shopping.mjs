// 画面: お買い物検索くん (検索・今日のお買い得・見に行く店の設定)。同じ操作を Node 版は API へ、C++ 版はフォームで送り、終わりの DB が同じことを確かめる
import { saveSettings } from '../lib/fake-llm-api.mjs';
import { startOutside } from '../lib/outside.mjs';
import { both, open, fixRow as fixScreenRow } from '../lib/screens.mjs';

const SHOP = '/ui/shopping';
const SETTINGS = `${SHOP}/settings`;

const offer = (name, price, more = '') => `<article><h2>${name}</h2><a href="/item?n=${price}">x</a><b class="price">${price}円</b>${more}</article>`;
const page = (body) => (_, res) => res.writeHead(200, { 'content-type': 'text/html; charset=utf-8' }).end(body);
const PAGES = () => ({ '/rice': page([offer('米 &lt;高い&gt;', 3000), offer('米 安い', 1000, '送料 500円'), offer('米 送料込み', 1200, '送料無料 50%OFF')].join('')), '/unsure': page(offer('謎の品', 500)) });

const source = (id, pageUrl, more) => ({ id, name: `店 ${id}`, kind: 'online', pageUrl, searchUrlTemplate: null, shippingMode: 'page', flatShippingYen: null, enabled: true, ...more });
const configOf = (base) => ({ defaultsVersion: 2, enabled: true, refreshHour: 7, maxItemsPerSource: 6, sources: [
  source('rice', `${base}/rice`, { name: '米の店 <b>' }), source('gone', `${base}/gone`), source('aeon-netsuper', 'https://a.test/', { name: 'ネット "店"', searchUrlTemplate: 'https://a.test/search/?q={query}', shippingMode: 'flat', flatShippingYen: 330, enabled: false }), source('maruetsu-online-delivery', 'https://m.test/', { enabled: false }),
] });

const shopping = (base) => {
  const config = configOf(base);
  const [rice, gone, aeon, maruetsu] = config.sources;
  const put = (more, sources, screen) => both('PUT', '/api/shopping/config', { ...config, ...more, sources }, screen);
  const search = (query, more) => both('POST', '/api/shopping/search', { query }, { path: `${SHOP}/search`, form: { query: ` ${query} ` }, ...more });
  const fields = { name: ' 直した店 ', kind: 'flyer', page: 'https://a.test/x', search: ' ', shipping: 'in_store', flat: '', enabled: '1' };
  const edited = { ...aeon, name: '直した店', kind: 'flyer', pageUrl: 'https://a.test/x', searchUrlTemplate: null, shippingMode: 'in_store', flatShippingYen: null, enabled: true };
  const save = (more) => ({ path: `${SETTINGS}/sources/aeon-netsuper/save`, form: { ...fields, ...more } });
  const added = source('source-00000000-0000-4000-8000-000000000000', 'https://n.test/', { name: '新しい店', searchUrlTemplate: 'https://n.test/?q={query}', shippingMode: 'flat', flatShippingYen: 200, enabled: false });
  return [
    open(SHOP, { shows: ['まだお買い得ニュースがありません', '送料込みで比べる'] }), open(`${SHOP}/search`, { form: { query: ' ' }, status: 400, shows: ['商品の名前を入力してください'] }), search('x'.repeat(121), { status: 400, shows: ['1〜120文字'] }),
    search('米', { shows: ['「米」は <strong>米の店 &lt;b&gt;</strong> が、送料込み <strong>1,200円</strong> で最安です', '総額 1,500円', '商品 1,000円 / 送料 500円', '送料 0円', '送料未確認', '総額未確定', '最安</span>', '3 件を比べました', '取得できなかった店 1 件', '店 gone', 'value="米"', '米 &lt;高い&gt;'] }),
    search('無い品', { shows: ['言い切れません', '当てはまる商品が見つかりませんでした'] }), both('POST', '/api/shopping/deals/refresh', undefined, { path: `${SHOP}/refresh`, form: { x: '1' }, shows: ['集め直しました', 'のお買い得 · ', '米 送料込み', '取得できなかった店'] }),
    open(SETTINGS, { shows: ['見に行く店 (4)', '米の店 &lt;b&gt;', 'ネットスーパー', '休み'] }), open(`${SETTINGS}?source=aeon-netsuper`, { shows: ['始めは休みにしてあります', 'search/?q={query}</code>', 'value="330"', 'value="flat" selected', 'value="ネット &quot;店&quot;"', '店を外す'] }), open(`${SETTINGS}?source=maruetsu-online-delivery`, { shows: ['公開の見学用の店'] }),
    open(`${SETTINGS}?source=new`, { shows: ['店を追加', 'value="in_store" selected'], hides: ['店を外す'] }), open(`${SETTINGS}?source=none`, { shows: ['class="detail" hidden'] }),
    put({ enabled: false, refreshHour: 23 }, config.sources, { path: SETTINGS, form: { hour: '23' }, shows: ['保存しました', 'value="23"'] }), put({ refreshHour: 1.5 }, config.sources, { path: SETTINGS, form: { enabled: '1', hour: '1.5' }, status: 400, shows: ['集める時刻は 0〜23'] }), put({}, config.sources, { path: SETTINGS, form: { enabled: '1', hour: '7' } }),
    put({}, [rice, gone, edited, maruetsu], { ...save({}), shows: ['保存しました', '直した店'] }),
    put({}, [rice, gone, { ...edited, name: '' }, maruetsu], { ...save({ name: ' ' }), status: 400, shows: ['店の名前を 80 文字'] }), put({}, [rice, gone, { ...edited, pageUrl: 'ftp://x/' }, maruetsu], { ...save({ page: 'ftp://x/' }), status: 400, shows: ['「直した店」: チラシ・セールの URL'] }),
    put({}, [rice, gone, { ...edited, searchUrlTemplate: 'https://a.test/' }, maruetsu], { ...save({ search: 'https://a.test/' }), status: 400, shows: ['{query} にしてください'] }), put({}, [rice, gone, { ...edited, shippingMode: 'flat' }, maruetsu], { ...save({ shipping: 'flat' }), status: 400, shows: ['決まった送料を 0〜1000000'] }),
    put({}, [rice, gone, edited, maruetsu, added], { path: `${SETTINGS}/sources/new/save`, form: { name: '新しい店', kind: 'online', page: 'https://n.test/', search: 'https://n.test/?q={query}', shipping: 'flat', flat: '200' }, shows: ['見に行く店 (5)', 'value="200"'] }),
    { screen: { path: `${SETTINGS}/sources/gone/delete`, form: { confirm: '外しますか？' }, shows: ['はい'] }, note: '確かめるまで外さない' }, put({}, [rice, edited, maruetsu, added], { path: `${SETTINGS}/sources/gone/delete`, form: { x: '1' }, shows: ['外しました', '見に行く店 (4)'] }), open(`${SETTINGS}/sources/gone/delete`, { form: { x: '1' }, status: 404, shows: ['もう設定にありません'] }),
  ];
};

export const ownSettings = ['shopping.config'];
export async function setup() {
  const outside = await startOutside(PAGES);
  if (!outside) throw new Error('偽の Web サーバの番地が要ります (lib/outside.mjs)');
  return { requests: shopping(outside.base), seed: (db) => saveSettings(db, { 'shopping.config': JSON.stringify(configOf(outside.base)) }), check: outside.check, stop: outside.stop };
}

export const variants = [
  // 一覧が壊れていても、検索と集め直しはできる
  { name: 'broken', seed: (db) => saveSettings(db, { 'shopping.latest_digest': 'x' }), requests: [both('GET', '/api/shopping/deals', undefined, { path: SHOP, shows: ['送料込みで比べる', 'お買い得の一覧を読めません', '↻ 今すぐ更新'] })] },
];

/** 足した店の id は乱数 */
export function fixRow(table, row) {
  if (table === 'app_settings' && row.value?.includes('source-')) return { ...row, value: row.value.replace(/source-[0-9a-f-]{36}/g, 'source-<id>') };
  return fixScreenRow(table, row);
}
