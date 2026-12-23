// WebPush: 鍵・試し送り・届かなくなった購読・送れなかったときの応答。端末に届く中身と署名は、偽の Push サービスで確かめる
import { startPush } from '../lib/fake-push.mjs';
import { startOutside, startOutsideTls } from '../lib/outside.mjs';

const test = (body, more = {}) => ({ method: 'POST', path: '/api/push/test', body, ...more });
// 通信に失敗したときの理由と、暗号の部品が断った理由は、文が違う
const maskReason = (text) => text.replace(/("status":0,"message":")(?!The subscription)[^"]*/g, '$1<理由>');
const list = { path: '/api/push/subscriptions' };
const key = { path: '/api/push/vapid-public-key' };

const STATUSES = { '/ok': 201, '/gone': 410, '/missing': 404, '/busy': 503, '/moved': 302, '/refused': 403, '/large': 413, '/drop': 'drop' };

export async function setup() {
  const push = await startPush({ statusOf: (path) => STATUSES[path.split('?')[0]] ?? 201 });
  const { keys } = push;
  const subscribe = (endpoint, own = keys) => ({ method: 'POST', path: '/api/push/subscribe', body: { endpoint, keys: own } });
  const padded = { p256dh: `${Buffer.from(keys.p256dh, 'base64url').toString('base64')}`, auth: Buffer.from(keys.auth, 'base64url').toString('base64') };
  return {
    env: push.env,
    seed: (db, dir) => push.seed(db, dir),
    requests: [
      { ...key, rewrite: (text) => text.replace(push.vapid.publicKey, '<種の鍵>') }, test({}),
      ...[{ title: '題', body: '本文\n2 行目 😀', url: '/?tab=x' }, { title: 5, body: null }, '[]', '壊れた', { title: '', body: '', url: '' }].map((body) => test(body)),
      subscribe('https://push.test:8443/phone?a=1', padded), test({ title: '別の書き方の鍵' }),
      ...Object.keys(STATUSES).flatMap((path) => [subscribe(`https://push.test${path}`), test({ title: path }, { rewrite: maskReason })]), list,
      subscribe('https://push.test/gone'), test({ title: 'つなぎ直したもの' }, { rewrite: maskReason }), list,
      ...Object.keys(STATUSES).map((_, index) => ({ method: 'DELETE', path: `/api/push/subscriptions/${index + 2}` })), test({}),
      subscribe('https://push.test/a', { p256dh: 'AAAA', auth: keys.auth }), subscribe('https://push.test/b', { p256dh: keys.p256dh, auth: 'AAAA' }),
      subscribe('https://push.test/c', { p256dh: Buffer.alloc(65, 4).toString('base64url'), auth: keys.auth }), test({}, { rewrite: maskReason }),
    ],
    check: push.check, stop: push.stop,
  };
}

// 宛先を差し替えず、証明書つきの偽の相手へ本当の道筋で送る
async function overTls() {
  const push = await startPush();
  const reachable = await startOutside(() => ({}));
  if (!reachable) {
    console.log('note push: 偽の Web サーバの番地がこの端末に無いので、TLS での送信は比べていない (lib/outside.mjs)');
    return { requests: [test({})], check: push.check, stop: push.stop };
  }
  await reachable.stop();
  const tls = await startOutsideTls(push.handler);
  const subscribe = (name) => ({ method: 'POST', path: '/api/push/subscribe', body: { endpoint: `${tls.url(name)}send?x=1`, keys: push.keys } });
  return {
    env: { ...tls.env, MEMORIA_PUSH_SERVICE_BASE: '', VAPID_PUBLIC_KEY: push.vapid.publicKey, VAPID_PRIVATE_KEY: push.vapid.privateKey },
    requests: ['trusted', 'misnamed', 'unknown'].map(subscribe).concat(test({ title: '暗号の先' }, { rewrite: maskReason })),
    check: () => [...push.check(), ...(push.received.length === 2 ? [] : [`TLS の相手に ${push.received.length} 回届いた`])],
    stop: async () => { await tls.stop(); await push.stop(); },
  };
}

export const variants = [
  { name: 'over-tls', setup: overTls },
  { name: 'first-run', requests: [{ ...key, rewrite: (text) => text.replace(/"B[\w-]{86}"/, '"<作った鍵>"') }, test({})] },
  {
    name: 'env-keys',
    setup: async () => {
      const push = await startPush();
      return {
        env: { ...push.env, VAPID_PUBLIC_KEY: push.vapid.publicKey, VAPID_PRIVATE_KEY: push.vapid.privateKey, VAPID_SUBJECT: 'https://me.test/contact' },
        requests: [key, { method: 'POST', path: '/api/push/subscribe', body: { endpoint: 'https://push.test/x', keys: push.keys } }, test({})],
        check: push.check, stop: push.stop,
      };
    },
  },
];
