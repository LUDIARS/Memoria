// MQTT で届く位置: 内蔵の broker (端末が直接つなぐ) と、よその broker の購読。行・WebSocket・端末への返事を比べる
import { isDeepStrictEqual } from 'node:util';

import { watchLive } from '../lib/live.mjs';
import { mosquittoPub, openPhone, sendRaw, startOutsideBroker } from '../lib/mqtt-phone.mjs';

const TST = Math.floor(Date.UTC(2026, 2, 5, 1) / 1000);
const TOPIC = 'owntracks/user/iphone';
const at = (index, more = {}) => JSON.stringify({ _type: 'location', acc: 14, alt: 38, batt: 81, cog: 270, conn: 'w', lat: 35.6 + index / 100, lon: 139.7, tid: 'KM', tst: TST + index * 60, vel: 3, ...more });

const MESSAGES = [
  ...[0, 1, 2].map((qos) => [TOPIC, at(qos), { qos, retain: qos === 1 }]), [TOPIC, at(1), { qos: 1 }], [TOPIC, at(3, { acc: null, alt: 'x', batt: 55.5, cog: undefined, conn: 5, vel: -1 })], [TOPIC, at(4, { tst: TST + 240.75 })],
  // 止まっている間は、前の行を書き換える
  ...[10, 11, 12, 13].map((index) => ['owntracks/user/時計', at(index, { lat: 35.1 })]),
  ...['owntracks/user/iphone/event', 'owntracks/user', 'owntracks//iphone', 'owntracks/user/', 'other/user/iphone', '/owntracks/user/iphone'].map((topic) => [topic, at(20)]),
  ...[{ lat: 91 }, { lat: '35' }, { lon: -180.5 }, { tst: '1' }, { tst: 1e20 }, { lat: null }, { _type: 'lwt' }, { _type: undefined }].map((more) => [TOPIC, at(21, more)]),
  ...['', '{', '[]', 'null', '"x"', '\ufeff{}', Buffer.from([0x7b, 0xff, 0x7d])].map((payload) => [TOPIC, payload]),
  [TOPIC, Buffer.concat([Buffer.from(at(30).slice(0, -1)), Buffer.from(',"名前":"'), Buffer.from([0xe3, 0x81]), Buffer.from('"}')]), { qos: 1 }],
  [TOPIC, at(31, { card: 'x'.repeat(100_000) }), { qos: 1 }], [TOPIC, at(32, { lat: -90, lon: 180 }), { qos: 2 }],
];
const RAW = {
  '3.1.1 の名乗り': '100d00044d5154540402003c000178', '名前なし': '100c00044d5154540402003c0000', '3.1 の名乗り': '100f00064d51497364700302003c000178', 'MQTT 5': '100e00044d5154540502003c00000178',
  '名乗る前': 'c000', 'HTTP': Buffer.from('GET / HTTP/1.1\r\n\r\n').toString('hex'), '名乗って問い合わせ': '100d00044d5154540402003c000178c000', '購読をやめる': '100d00044d5154540402003c000178a2050007000161',
};

const shim = new URL('../fixtures/aedes-shim.mjs', import.meta.url).href;
const ENV = { MEMORIA_MQTT_BROKER: 'on', NODE_OPTIONS: `--import ${shim}` };
const liveOf = (group) => watchLive({ path: '/ws/locations', group });
const allLive = liveOf((message) => message.type);
const onlyFixes = liveOf((message) => (message.type === 'location.resolved' ? null : message.type));
const saved = (count) => ({ path: '/api/locations/recent?limit=500', note: '名前を調べ終わるまで待つ', until: ({ points }) => points.length === count && points.every((point) => point.place_source !== null || point.place_resolved_at !== null) });

/** steps(server) は端末から見えたことを返す。両方で同じになるはず */
const compareSteps = (steps, settle = async () => {}, live = allLive) => async (ports, servers) => {
  const socket = await live(ports);
  const [expected, actual] = await Promise.all(servers.map(steps));
  await settle();
  return {
    async finish() {
      const problems = isDeepStrictEqual(expected, actual) ? [] : [`端末から見えたこと\n--- Node\n${JSON.stringify(expected, null, 1)}\n--- C++\n${JSON.stringify(actual, null, 1)}`];
      return [...problems, ...await socket.finish()];
    },
  };
};

const phoneSteps = (serverDir) => async ({ mqttPort }) => {
  const seen = {};
  const phone = await openPhone(serverDir, mqttPort, { clientId: 'iphone', clean: false, keepalive: 1, will: { topic: TOPIC, payload: '{"_type":"lwt","tst":1}', qos: 1, retain: true } });
  if (phone.code !== undefined) throw new Error(`つながらない: ${phone.code}`);
  await phone.subscribeAsync(['owntracks/+/+', 'owntracks/user/iphone/cmd'], { qos: 1 }); // 認められる QoS は違う (C++ 版は 0)
  for (const [topic, payload, options] of MESSAGES) await phone.publishAsync(topic, payload, options);
  await new Promise((resolve) => setTimeout(resolve, 2_500)); // 1 秒ごとの知らせだけで、つながりが保たれる
  seen.isKept = phone.connected;
  await phone.unsubscribeAsync('owntracks/+/+');
  const closed = new Promise((resolve) => phone.once('close', () => resolve('前のほうが切られた')));
  const again = await openPhone(serverDir, mqttPort, { clientId: 'iphone', protocolId: 'MQIsdp', protocolVersion: 3 });
  seen.sameName = await closed;
  await again.publishAsync('owntracks/user/again', at(40), { qos: 2 });
  await again.endAsync();
  for (const [name, bytes] of Object.entries(RAW)) seen[name] = await sendRaw(mqttPort, Buffer.from(bytes, 'hex'));
  for (const [index, args] of [['-q', '0'], ['-q', '1'], ['-q', '2', '-V', 'mqttv31'], ['-q', '1', '-r', '-i', 'pub']].entries()) seen[`mosquitto_pub ${args.join(' ')}`] = await mosquittoPub(mqttPort, '-t', 'owntracks/pub/phone', '-m', at(50 + index), ...args);
  return seen;
};
const PHONE_ROWS = 6 + 2 + 3 + 1; // iphone の 0〜4 と小数の時刻は 1 行、時計は止まったままで 2 行、30〜32、again

export const env = ENV;
export const setup = async ({ serverDir }) => {
  const hasPub = await mosquittoPub(1, '-t', 'x', '-m', 'x') !== null;
  if (!hasPub) console.log('note mqtt: mosquitto_pub が無いので、それでの送信は比べていない');
  return { watch: compareSteps(phoneSteps(serverDir)), requests: [saved(PHONE_ROWS - 1 + (hasPub ? 4 : 0))], stop: async () => {} };
};

const LOGINS = [['me', 'secret-鍵'], ['me', 'x'], ['x', 'secret-鍵'], ['me', undefined], [undefined, undefined]];
export const variants = [
  {
    name: 'login',
    env: { ...ENV, MEMORIA_MQTT_USERNAME: 'me', MEMORIA_MQTT_PASSWORD: 'secret-鍵', MEMORIA_MQTT_TOPIC: 'owntracks/#', MEMORIA_USER_ID: '利用者' },
    setup: async ({ serverDir }) => ({
      watch: compareSteps(async ({ mqttPort }) => {
        const seen = [];
        for (const [index, [username, password]] of LOGINS.entries()) {
          const phone = await openPhone(serverDir, mqttPort, { username, password });
          seen.push(phone.code ?? 'つながった');
          if (phone.code !== undefined) continue;
          await phone.publishAsync('owntracks/user/iphone/more', at(index), { qos: 1 });
          await phone.endAsync();
        }
        return seen;
      }),
      requests: [saved(1)], stop: async () => {},
    }),
  },
  {
    // Node 版は、この道で届いた位置の名前を、次の起動まで調べない
    name: 'outside-broker',
    env: {},
    setup: async ({ serverDir }) => {
      const { broker, port, stop } = await startOutsideBroker(serverDir, (_client, username, password, done) => done(null, username?.toString() === 'me' && password?.toString() === 'secret'));
      const joined = [];
      broker.on('subscribe', (subscriptions, client) => joined.push([client.id.replace(/\d+$/, '<番号>'), subscriptions]));
      const publish = (packet) => new Promise((resolve, reject) => { broker.publish(packet, (error) => (error ? reject(error) : resolve())); });
      return {
        env: { MEMORIA_MQTT_URL: `mqtt://127.0.0.1:${port}`, MEMORIA_MQTT_USERNAME: 'me', MEMORIA_MQTT_PASSWORD: 'secret' },
        watch: compareSteps(async () => null, async () => {
          while (new Set(joined.map(([id, topics]) => id + JSON.stringify(topics))).size < 1 || joined.length < 2) await new Promise((resolve) => setTimeout(resolve, 50));
          // aedes は、"+" の入った購読には QoS を下げずに送ってしまう。決まりどおりの broker (mosquitto) に合わせて、1 までにする
          for (const [topic, payload, { qos = 0, retain = false } = {}] of MESSAGES) await publish({ topic, payload, qos: Math.min(qos, 1), retain });
          await publish({ topic: 'owntracks/user/last', payload: at(60), qos: 1 });
        }, onlyFixes),
        fixRow: (table, row) => (table === 'gps_locations' ? { ...row, place_resolved_at: null, place_source: null, place_name: null, place_address: null } : row),
        requests: [{ path: '/api/locations/recent?limit=500', until: ({ points }) => points.some((point) => point.device_id === 'last'), rewrite: () => '{}', note: '最後の 1 つが届くまで待つ' }],
        stop,
      };
    },
  },
];
