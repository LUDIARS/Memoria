// インターネットの代わりに立てる、偽の Web サーバ。
// 本体は私設アドレスへの取得を断るので、公開の範囲にある「文書用のアドレス」(RFC 5737) をこの端末に足して、そこで待つ:
//   sudo ip addr add 198.51.100.7/32 dev lo
import { execFileSync } from 'node:child_process';
import { once } from 'node:events';
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { createServer } from 'node:http';
import { createServer as createTlsServer } from 'node:https';
import { tmpdir } from 'node:os';
import { join } from 'node:path';

export const OUTSIDE_ADDRESS = '198.51.100.7';

/**
 * pages(base) は { パス: (req, res) => void }。アドレスを足していない端末では null を返す。
 * Node 版と C++ 版は同じ相手に同じ要求を 1 つずつ送るはずなので、check は「同じ要求が偶数個ずつ届いたか」を見る。
 * headers は、比べる見出しの名前 (無ければ全部)。
 */
export async function startOutside(pages, { headers } = {}) {
  const received = new Map();
  let handlers = {};
  const server = createServer((req, res) => {
    const key = JSON.stringify([req.method, req.url, headers ? '' : req.httpVersion, Object.entries(req.headers).filter(([name]) => headers?.includes(name) ?? true).sort()]);
    received.set(key, (received.get(key) ?? 0) + 1);
    const handler = handlers[req.url.split('?')[0]];
    if (handler) handler(req, res);
    else { res.writeHead(404); res.end('no such page'); }
  });
  server.listen(0, OUTSIDE_ADDRESS);
  try {
    await once(server, 'listening');
  } catch (error) {
    if (error.code === 'EADDRNOTAVAIL') return null;
    throw error;
  }
  const base = `http://${OUTSIDE_ADDRESS}:${server.address().port}`;
  handlers = pages(base);
  return {
    base,
    check: () => [...received].filter(([, count]) => count % 2 !== 0).map(([key, count]) => `${key} が ${count} 回`),
    stop: () => new Promise((resolve) => { server.close(resolve); server.closeAllConnections(); }),
  };
}

/**
 * 証明書つきの偽の相手。trusted の証明書だけを、両方の本体に信じさせる (env)。
 * misnamed は信じている証明書だが別の相手のもの、unknown は知らない証明書。
 * more は { 名前: ハンドラ }。trusted と同じ証明書で、番地 (ポート) を分けて立てる。
 */
export async function startOutsideTls(handler, more = {}) {
  const dir = mkdtempSync(join(tmpdir(), 'memoria-outside-tls-'));
  const certificate = (name, subject) => {
    const [key, cert] = [join(dir, `${name}.key`), join(dir, `${name}.pem`)];
    execFileSync('openssl', ['req', '-x509', '-newkey', 'rsa:2048', '-nodes', '-days', '1', '-keyout', key, '-out', cert,
      '-subj', `/CN=${name}`, '-addext', `subjectAltName=${subject}`], { stdio: 'ignore' });
    return { key: readFileSync(key), cert: readFileSync(cert) };
  };
  const servers = {};
  const certificates = {
    trusted: certificate('trusted', `IP:${OUTSIDE_ADDRESS}`), misnamed: certificate('misnamed', 'IP:198.51.100.8,DNS:other.test'), unknown: certificate('unknown', `IP:${OUTSIDE_ADDRESS}`),
  };
  const sites = [...Object.entries(certificates).map(([name, certificate]) => [name, certificate, handler]), ...Object.entries(more).map(([name, own]) => [name, certificates.trusted, own])];
  for (const [name, options, handle] of sites) {
    servers[name] = createTlsServer(options, handle);
    servers[name].on('tlsClientError', () => {}); // 断られるのが正しい相手もある
    servers[name].listen(0, OUTSIDE_ADDRESS);
    await once(servers[name], 'listening');
  }
  const authorities = join(dir, 'authorities.pem');
  execFileSync('sh', ['-c', 'cat "$1" "$2" > "$3"', 'sh', join(dir, 'trusted.pem'), join(dir, 'misnamed.pem'), authorities]);
  return {
    url: (name) => `https://${OUTSIDE_ADDRESS}:${servers[name].address().port}/`,
    env: { NODE_EXTRA_CA_CERTS: authorities, SSL_CERT_FILE: authorities },
    stop: async () => {
      await Promise.all(Object.values(servers).map((server) => new Promise((resolve) => { server.close(resolve); server.closeAllConnections(); })));
      rmSync(dir, { recursive: true, force: true });
    },
  };
}
