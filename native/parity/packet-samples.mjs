// 通信の記録の見比べの種: PacketMonitor が書く raw.tsv と meta.json、プロセスとソケットの一覧、逆引きの名前
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

import { makeRandom } from './lib/samples.mjs';

const HEADER = 'frame.time_epoch\t_ws.col.Protocol\tip.src\tip.dst\ttcp.srcport\ttcp.dstport\tudp.srcport\tudp.dstport\tsni\thost\tdns';
const LOCAL = ['192.0.2.10', '192.0.2.11', '2001:db8::10'];
const REMOTE = ['1.1.1.1', '8.8.8.8', '104.31.255.255', '104.32.0.0', '198.41.223.255', '198.41.224.0', '172.64.0.1', '172.72.0.0', '162.159.9.9', '203.0.113.5', '203.0.113.6', '198.51.100.20', '169.254.1.2', '127.0.0.1', '::1', 'fe80::1', '2001:db8::20', '2001:db8::21', '001.1.1.1', '1.1.1.300', '', '1.2.3.4,5.6.7.8'];
const NAMES = ['', '', '', 'api.anthropic.com', 'ANTHROPIC.com', 'notanthropic.com', 'x.derp.tailscale.com', 'tailscale.com', 'ec2-1.ap-northeast-1.compute.amazonaws.com', 'amazonaws.com', 'teams.microsoft.com', 'example.test', '日本語.test', 'a|b|c:d', 'x.com', 'max.com', 'api.example.test', '壊れ\ufffd'];
const PROTOCOLS = ['TCP', 'TLSv1.3', 'tlsv1.2', 'QUIC', 'UDP', 'DNS', 'HTTP', 'SSH', 'MDNS', 'ICMP', 'HTTP/JSON', ''];

export function randomLine(random, times) {
  const isOut = random.int(5) > 1;
  const [here, there] = [random.pick(random.int(12) === 0 ? REMOTE : LOCAL), random.pick(random.int(12) === 0 ? LOCAL : REMOTE)];
  const isUdp = random.int(3) === 0;
  const [a, b] = [random.pick(['443', '80', '50000', '7844', '']), random.pick(['50001', '443', '53', ''])];
  const line = [random.pick(times), random.pick(PROTOCOLS), ...(isOut ? [here, there] : [there, here]), ...(isUdp ? ['', '', a, b] : [a, b, '', '']), random.pick(NAMES), random.pick(NAMES), random.pick(NAMES)];
  if (random.int(20) === 0) line.length = random.int(11);
  if (random.int(20) === 0) line.push('余分な列', 'x');
  return line.join('\t');
}

export function randomLog(random, count, times) {
  const lines = Array.from({ length: count }, () => randomLine(random, times));
  return [HEADER, ...lines].map((line) => line + random.pick(['\n', '\n', '\r\n'])).join('') + random.pick(['', randomLine(random, times), '\n\n\n', `${randomLine(random, times)}\r`]);
}

/** 差し込み口 1 つ分。meta が文字列ならそのまま書く。raw が無ければ raw.tsv を置かない */
export function writeAdapters(root, adapters) {
  for (const { dir, meta, raw } of adapters) {
    mkdirSync(join(root, dir), { recursive: true });
    if (meta !== undefined) writeFileSync(join(root, dir, 'meta.json'), typeof meta === 'string' ? meta : JSON.stringify(meta));
    if (raw !== undefined) writeFileSync(join(root, dir, 'raw.tsv'), raw);
  }
  return root;
}

const meta = (name, index, more) => ({ Friendly: name, Alias: `${name} の別名`, Index: index, LocalIps: LOCAL, ...more });

/** http.mjs の領域が読む置き場。新しい行・古い行・壊れた meta・大きすぎる記録を混ぜる */
export function writeCaptureLogs(root) {
  const random = makeRandom(20);
  const now = Date.now() / 1000;
  const times = [now - 60, now - 5 * 60, `${now - 20 * 60}`, now - 40 * 60, now - 86_400, 0, '', 'x', 'Infinity', `0x${Math.floor(now - 90).toString(16)}`, now + 60].map(String);
  // 32 MiB を超える分は読まない。境目は多バイトの文字の途中に当たる
  const filler = `${now}\tTCP\t192.0.2.10\t9.9.9.9\t1\t2\t\t\t${'古'.repeat(300)}.test\t\t\n`;
  const recent = `${now}\tTCP\t192.0.2.10\t9.9.9.9\t1\t2\t\t\t新しい.test\t\t\n`;
  const big = Buffer.concat([Buffer.from(`${HEADER}\n${now}\tTCP\t192.0.2.10\t9.9.9.9\t1\t2\t\t\t最初.test\t\t\n`), Buffer.alloc(33 * 1024 * 1024, filler), Buffer.from(`\n${recent.repeat(3)}`)]);
  writeFileSync(join(root, 'フォルダではない'), 'x');
  writeAdapters(root, [
    { dir: 'Wi-Fi', meta: `\ufeff${JSON.stringify(meta('Wi-Fi', 3))}`, raw: randomLog(random, 600, times) },
    { dir: 'イーサネット 2', meta: meta('イーサネット 2', '4', { LocalIps: LOCAL.slice(0, 1) }), raw: randomLog(random, 200, times) },
    { dir: 'big', meta: meta('big', 9), raw: big },
    { dir: 'broken-bytes', meta: meta('broken-bytes', 1), raw: Buffer.concat([Buffer.from(`${HEADER}\n1\tTCP\t192.0.2.10\t9.9.9.9\t1\t2\t\t\t`), Buffer.from([0xff, 0xe3, 0x81]), Buffer.from('\t\t\n1\tTCP\t192.0.2.10\t9.9.9.9\t1\t2\t\t\t\0\t\t')]) },
    { dir: 'no-raw', meta: meta('no-raw', 5) }, { dir: 'empty', meta: {}, raw: '' }, { dir: 'header-only', meta: { Friendly: null, Alias: 5, LocalIps: null }, raw: HEADER }, { dir: 'one-ip', meta: meta('one-ip', 1.5, { LocalIps: '192.0.2.10' }), raw: randomLog(random, 20, times) },
    { dir: 'no-meta', raw: 'x' }, { dir: 'broken-meta', meta: '{', raw: 'x' }, { dir: 'number', meta: '5', raw: randomLog(random, 5, times) }, { dir: 'mixed-ips', meta: meta('x', 1, { LocalIps: ['', 5, null, '192.0.2.10'] }), raw: randomLog(random, 30, times) },
  ]);
}

const PROCESSES = ['chrome.exe', 'claude.exe', 'svchost.exe', 'Idle.exe', '日本語.exe', '.exe', '', '?'];
const REMOTE_NAMES = { '1.1.1.1': 'one.one.one.one', '8.8.8.8': 'dns.google', '203.0.113.5': 'same.example.test', '203.0.113.6': 'same.example.test', '198.51.100.20': 'api.example.test', '2001': 'x.compute.amazonaws.com', '104.32.0.0': 'edge.slack.com', '127.0.0.1': 'localhost', '169.254.1.2': 'near.test' };

function randomConnections(random) {
  const ports = [443, 80, 53, 7844, 49151, 49152, 50000, 50001, 65535, 0];
  const base = (path) => ({
    proto: random.pick(['TCP', 'TCP', 'UDP']), pid: random.int(5) * 1000, proc: random.pick(PROCESSES), path: random.pick(path),
    local_ip: random.pick(LOCAL), local_port: random.pick(ports), remote_ip: random.pick([...REMOTE, '2001', 'fe80']), remote_port: random.pick(ports),
  });
  const paths = ['', 'C:\\Program Files\\a.exe', 'D:\\b.exe', 'C:\\日本語\\c.exe'];
  const has = random.int(3);
  return {
    sockets: Array.from({ length: random.int(120) }, () => ({ src: 'tcp_state', ...base(paths), state: 'Established' })),
    events: has === 0 ? [] : Array.from({ length: random.int(120) }, () => ({ src: 'sysmon_event3', ...base(paths), initiated: random.pick(['true', 'false', '', 'True']), time: '' })),
    sysmon_available: has > 0, sysmon_error: has > 0 ? null : random.pick([null, '', '権限がありません', 'x'.repeat(300)]),
  };
}

/** llm.mjs の packets。since_minutes ごとに Node 版の控えが分かれるので、60 個まで */
export const packetSamples = Array.from({ length: 50 }, (_, index) => {
  const random = makeRandom(index + 1);
  const times = ['0', '9999999999', '9999999999.5', ''];
  return {
    names: REMOTE_NAMES, connections: randomConnections(random),
    adapters: Array.from({ length: 1 + random.int(3) }, (_, n) => ({ dir: `a${n}`, meta: meta(`a${n}`, n), raw: randomLog(random, random.pick([5, 60, 400]), times) })),
    paths: [`summary?since_minutes=${index + 1}&top_n=${random.pick([1, 5, 200])}`, `summary?since_minutes=${index + 1}&resolve_ptr=0`, `processes?since_minutes=${index + 1}`, `processes?since_minutes=${index + 1}&top_n=2&per_proc_top=3`],
  };
});
