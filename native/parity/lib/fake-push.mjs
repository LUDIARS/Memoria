// ブラウザの Push サービスと、その先の端末の代わり。暗号文は毎回変わるので、端末の鍵で復号した中身を比べる。
// 署名 (VAPID) も、購読に使われた公開鍵のものかまで確かめる。Portus と web-push のどちらとも別に書いてある
import { createDecipheriv, createECDH, createPublicKey, hkdfSync, randomBytes, verify } from 'node:crypto';
import { once } from 'node:events';
import { writeFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { join } from 'node:path';

const HEADERS = ['ttl', 'urgency', 'content-type', 'content-encoding'];
const HOST = 'https://push.test:8443';
const KEY_BYTES = 65;
const PRIVATE_KEY_BYTES = 32;
const TWELVE_HOURS_S = 12 * 3600;
const CLOCK_SLACK_S = 120;
const SETTLE_MS = 10_000;

const b64 = (bytes) => bytes.toString('base64url');
const newKey = () => { const ecdh = createECDH('prime256v1'); ecdh.generateKeys(); return ecdh; };

/** RFC 8291 (aes128gcm、1 レコード) を復号する。 */
function open(sealed, phone) {
  const [salt, idLength] = [sealed.subarray(0, 16), sealed[20]];
  const senderKey = sealed.subarray(21, 21 + idLength);
  const secret = phone.ecdh.computeSecret(senderKey);
  const info = Buffer.concat([Buffer.from('WebPush: info\0'), phone.ecdh.getPublicKey(), senderKey]);
  const ikm = Buffer.from(hkdfSync('sha256', secret, phone.auth, info, 32));
  const key = Buffer.from(hkdfSync('sha256', ikm, salt, 'Content-Encoding: aes128gcm\0', 16));
  const nonce = Buffer.from(hkdfSync('sha256', ikm, salt, 'Content-Encoding: nonce\0', 12));
  const body = sealed.subarray(21 + idLength);
  const decipher = createDecipheriv('aes-128-gcm', key, nonce);
  decipher.setAuthTag(body.subarray(-16));
  const plain = Buffer.concat([decipher.update(body.subarray(0, -16)), decipher.final()]);
  if (plain.at(-1) !== 2) throw new Error('最後のレコードの印がありません');
  return plain.subarray(0, -1).toString('utf8');
}

/** VAPID (RFC 8292) の見出しを確かめて、中の主張を返す。 */
function readVapid(authorization, publicKey) {
  const [, token, key] = /^vapid t=(\S+), k=(\S+)$/.exec(authorization);
  if (key !== publicKey) throw new Error('購読に使った公開鍵と違います');
  const point = Buffer.from(key, 'base64url');
  if (point.length !== KEY_BYTES) throw new Error('公開鍵の長さが違います');
  const jwk = { kty: 'EC', crv: 'P-256', x: b64(point.subarray(1, 33)), y: b64(point.subarray(33)) };
  const [header, claims, signature] = token.split('.');
  const isValid = verify('sha256', Buffer.from(`${header}.${claims}`), { key: createPublicKey({ key: jwk, format: 'jwk' }), dsaEncoding: 'ieee-p1363' }, Buffer.from(signature, 'base64url'));
  if (!isValid) throw new Error('署名が合いません');
  const { exp, ...rest } = JSON.parse(Buffer.from(claims, 'base64url'));
  if (Math.abs(exp - Date.now() / 1000 - TWELVE_HOURS_S) > CLOCK_SLACK_S) throw new Error(`期限が 12 時間後ではありません: ${exp}`);
  return { header: JSON.parse(Buffer.from(header, 'base64url')), ...rest };
}

/** statusOf(パス) は返す状態 (省けば 201)。'drop' なら返事をせずに切る。 */
export async function startPush({ statusOf = () => 201 } = {}) {
  const phone = { ecdh: newKey(), auth: randomBytes(16) };
  const server = newKey();
  // getPrivateKey は先頭の 0 のバイトを落とす (256 回に 1 回ほど)。32 バイトに戻してから文字にする
  const privateKey = server.getPrivateKey();
  const vapid = { publicKey: b64(server.getPublicKey()), privateKey: b64(Buffer.concat([Buffer.alloc(PRIVATE_KEY_BYTES - privateKey.length), privateKey])) };
  const received = [];
  const problems = [];
  const handler = async (req, res) => {
    const chunks = [];
    for await (const chunk of req) chunks.push(chunk);
    try {
      const text = open(Buffer.concat(chunks), phone);
      // 端末は JSON として読むので、キーの順は比べない。長さで切れた絵文字の片割れは、わざと変えた所なので除く
      const payload = text.startsWith('{') ? Object.entries(JSON.parse(text, (_, value) => (typeof value === 'string' ? value.replace(/\p{Surrogate}/gu, '') : value))).sort(([a], [b]) => (a < b ? -1 : 1)) : text;
      received.push(JSON.stringify([req.method, req.url, HEADERS.map((name) => req.headers[name]), readVapid(req.headers.authorization, vapid.publicKey), payload]));
    } catch (error) {
      problems.push(`WebPush: ${req.url}: ${error.message}`);
    }
    const status = statusOf(req.url);
    if (status === 'drop') { req.socket.destroy(); return; }
    res.writeHead(status, { location: '/elsewhere' });
    res.end('理由の文');
  };
  const http = createServer(handler);
  http.listen(0, '127.0.0.1');
  await once(http, 'listening');
  const unpaired = () => [...new Set(received)].map((key) => [key, received.filter((other) => other === key).length]).filter(([, count]) => count % 2 !== 0)
    .map(([key, count]) => `WebPush: ${key} が ${count} 回`);
  return {
    env: { MEMORIA_PUSH_SERVICE_BASE: `http://127.0.0.1:${http.address().port}` },
    vapid, received, handler,
    keys: { p256dh: b64(phone.ecdh.getPublicKey()), auth: b64(phone.auth) },
    seed(db, dir) {
      writeFileSync(join(dir, 'vapid.json'), JSON.stringify(vapid, null, 2));
      db.prepare("INSERT INTO push_subscriptions (endpoint, p256dh, auth, label, created_at) VALUES (?, ?, ?, '見比べ', '2026-01-01 00:00:00')").run(`${HOST}/phone?a=1`, this.keys.p256dh, this.keys.auth);
    },
    /** 知らせは裏で送られるので、両方から届きそろうまで待つ。 */
    async settle() {
      const deadline = Date.now() + SETTLE_MS;
      await new Promise((resolve) => setTimeout(resolve, 300));
      while (unpaired().length > 0 && Date.now() < deadline) await new Promise((resolve) => setTimeout(resolve, 100));
    },
    check: () => [...problems, ...unpaired()],
    stop: () => new Promise((resolve) => { http.close(resolve); http.closeAllConnections(); }),
  };
}
