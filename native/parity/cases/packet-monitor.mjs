// 通信の記録: raw.tsv のまとめ、登録した宛先、名前引き、AI の見立て、tshark で中身を見る口。
// Windows だけの所 (プロセスとソケット) と逆引きの名前を混ぜたまとめは、llm.mjs の packets で比べる
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

import { NO_CLAUDE, replyMark, saveSettings, startFakeApi } from '../lib/fake-llm-api.mjs';
import { maskNow } from '../lib/compare.mjs';
import { writeCaptureLogs } from '../packet-samples.mjs';

const fakeTshark = fileURLToPath(new URL('../fixtures/bin/fake-tshark.sh', import.meta.url));
const get = (path, more) => ({ path: `/api/packet-monitor/${path}`, ...more });
const post = (path, body, note) => ({ method: 'POST', path: `/api/packet-monitor/${path}`, body, note });
const remove = (key) => ({ method: 'DELETE', path: `/api/packet-monitor/registered/${key}` });
// Node 版は、復号された鍵をもう一度復号するので、「%」を含むものを外せない。C++ 版は登録したとおりの鍵で外す
const removed = (key, ok) => ({ ...remove(encodeURIComponent(key)), native: (response) => response.status === 200 && JSON.parse(response.body).ok === ok });
const summary = (query = '') => get(`summary?resolve_ptr=0${query}`);

const reads = [
  summary(), summary('&top_n=3'), summary('&top_n=2.9'), summary('&top_n=0'), summary('&top_n=-5'), summary('&top_n=9999'), summary('&top_n=x'), summary('&since_minutes=30'), summary('&since_minutes=100000'), summary('&since_minutes=1.5'), summary('&since_minutes=-3'), summary('&since_minutes=Infinity'),
  get('well-known'), get('processes'), get('processes?since_minutes=0&top_n=x&per_proc_top=0'), get('processes?since_minutes=61&top_n=1000'), get('registered'),
];
const registering = [
  ...[{}, { key: 5 }, { key: ' ' }, 'null', '[]', '{', '"x"'].map((body) => post('registered', body)),
  ...[{ key: ' example.test ', note: '確認した' }, { key: 'Zeta.test' }, { key: 'zeta.test', note: 5 }, { key: '10.0.0.2' }, { key: '10.0.0.10' }, { key: '100% の宛先' }, { key: '名前 😀/?#', note: '"引用"\n改行\u0001' }, { key: 'example.test', note: '書き直し' }, { key: '203.0.113.9' }].map((body) => post('registered', body)),
  get('registered'), summary(), remove('zeta.test'), remove('zeta.test'), remove('none'), remove(encodeURIComponent('名前 😀/?#')), removed('100% の宛先', true), removed('100%25 の宛先', false), remove('kept'), remove(''), get('registered'),
];
// hosts に名前がいくつもあるとき、どれを答えるかは部品で違う
const anyName = (body) => body.replace(/"name":"[^"]+"/g, '"name":"<引けた>"');
const looking = [
  ...[{}, 'null', { ips: 'x' }, { ips: [] }, { ips: [5, null] }].map((body) => post('lookup-ptr', body)),
  ...[{ ips: ['127.0.0.1', 'これは番地ではない', '', '127.0.0.1', 5, '1.2.3', '999.1.1.1'], timeout_ms: 1 }, { ips: ['127.0.0.1', '256.0.0.1'], force: true, timeout_ms: 'x' }, { ips: Array.from({ length: 25 }, (_, i) => `x${i}`) }].map((body) => ({ ...post('lookup-ptr', body), rewrite: anyName })),
];

const flows = [{ proto: 'TCP', remote_ip: '1.2.3.4', remote_port: 443, count: 5 }, { proto: null, remote_ip: ['a', null], remote_port: '80', count: '7' }, null, 5, { count: 'x' }, { count: 1.5, proto: { a: 1 } }];
const identifying = [
  ...[{}, 'null', { target: ' ' }, { target: 5 }].flatMap((body) => [post('identify-with-ai', body), post('identify-process', body)]), post('identify-process', { process: '' }),
  ...[
    { name: ' Anthropic ', confidence: 0.9, reasoning: ' 名前から ' }, { name: 'x', confidence: 5 }, { name: 'x', confidence: -1, reasoning: 5 }, { name: 'x', confidence: '0.5' }, { name: ' ' }, { name: 5 }, 'JSON ではない', '', '[{"name":"配列の中"}]', '```json\n{"name":"囲み"}\n``` 後ろ {"name":"外"}', '```JSON\n{"name":"大文字"}```',
    '前置き {"name": 壊れ}', `{"name":"長い","reasoning":"${'あ'.repeat(1200)}"}`, `読めない長い返事${'い'.repeat(1200)}`, '}{', '```\n```', 'null',
  ].map((reply, index) => post('identify-with-ai', {
    target: ` 宛先 ${index} ${replyMark(reply)} `, ...index % 2 === 0 && { remotes: [...flows, ...Array.from({ length: 20 }, (_, i) => ({ proto: 'UDP', remote_ip: `10.0.0.${i}`, remote_port: i, count: i }))], hint: ' api.test ', ptr: ' ptr.test ', processes: ['a.exe', 5, '日本 語.exe', ''] }, ...index === 1 && { remotes: 'x', hint: 5, processes: [5] }, ...index === 3 && { processes: Array.from({ length: 12 }, (_, i) => `p${i}`), remotes: [] },
  })),
  ...[
    { vendor: ' Microsoft ', product: 'Host', category: 'system', description: '説明', expected_behavior: 'HTTPS', confidence: 0.5 }, { vendor: 5, confidence: 2 }, 'だめ', `{"product":"${'長'.repeat(1100)}"}`, '```json\n{"product":"囲み","category":" "}\n```',
  ].map((reply, index) => post('identify-process', {
    process: ` svchost.exe ${index} ${replyMark(reply)}`, ...index % 2 === 0 && { pids: [4, '5', 6.5, null, ...Array.from({ length: 12 }, (_, i) => i)], paths: ['C:\\Windows\\svchost.exe', 5, 'D:\\日本語\\a.exe', '1', '2', '3', '4'], outbound: [...flows, ...flows], inbound: 'x' }, ...index === 1 && { pids: [], paths: [], inbound: flows },
  })),
  { path: '/api/queue/items', rewrite: (body) => body.replace(/("(?:enqueued|started|finished)At":)\d+/g, '$1"<time>"') },
];

const inspect = (target, more = {}, note = undefined) => post('inspect', { target, adapter_index: 3, ...more }, note);
const badTargets = ['', ' ', 5, null, 'a b', 'a;b', 'host or port 1', '-a.test', 'a-.test', 'a..test', '.', 'a..', '1.2.3', '1.2.3.256', '01.2.3.4', 'a.123', '123', '::1%eth0', 'fe80::1%1', '日本語.test', `${'a'.repeat(64)}.test`, `${'a.'.repeat(127)}`, `${'a.'.repeat(126)}ab`, 'a\nb', '"x"', 'a_b.test', '1.2.3.4/8', '[::1]'];
const inspecting = [
  post('inspect', 'null'), post('inspect', '{'), ...badTargets.map((target) => inspect(target)),
  ...['x', undefined, '1e999', {}, [1, 2]].map((adapter_index) => inspect('args.test', { adapter_index })), post('inspect', '{"target":"args.test","adapter_index":1e999}'),
  inspect('args.test'), inspect(' args.test ', { max_packets: 5 }, '2 度目は控え'), inspect('args.test', { adapter_index: 0 }), inspect('args.test', { adapter_index: null }, '1 番と同じ控え'), inspect('ARGS.test.', { adapter_index: '7.9', max_packets: 1.5, max_seconds: 2.5 }), inspect('args.test', { adapter_index: 100, max_packets: 1000, max_seconds: 100 }), inspect('args.test', { adapter_index: -4, max_packets: -1, max_seconds: -1 }), inspect('x--y.test', { max_packets: 'x', max_seconds: '3' }),
  inspect('192.0.2.1'), inspect('2001:db8::1'), inspect('::'), inspect('::ffff:1.2.3.4'), inspect(`${'a'.repeat(63)}.test`),
  summary(), inspect('args.test', {}, 'まとめのあとは取り直す'),
  ...['frames', 'quiet', 'fails', 'fails-quietly', 'fails-with-text', 'dies', 'dies-quietly', 'huge', 'huge-wide', 'broken-text', 'many-errors'].map((scene) => inspect(`${scene}.test`)), inspect('hangs.test', { max_seconds: 1 }), inspect('hangs-quietly.test', { max_seconds: 1 }), { ...summary(), note: 'まだ動いている' },
];

const kept = JSON.stringify([{ key: 'kept', note: '前から', extra: { a: [1] } }, { key: '' }, { key: 5 }, null, 'x', { key: '198.51.100.20' }, { key: 'kept', note: '後のもの' }, { key: 'api.example.test', added_at: '2020-01-01T00:00:00.000Z' }]);
const registeredFile = (server) => maskNow(readFileSync(join(dirname(server.dbPath), 'packet-monitor-registered.json'), 'utf8'));

// 「%」を含む鍵を外す要求は、Node 版だけが失敗の記録を残す
export const fixRow = (table, row) => (table !== 'app_http_errors' ? row : row.status === 500 && row.path.startsWith('/api/packet-monitor/registered/') ? null : { ...row, id: 0 });

export async function setup() {
  const api = await startFakeApi();
  const work = mkdtempSync(join(tmpdir(), 'memoria-packets-'));
  writeCaptureLogs(work);
  return {
    requests: [...reads, ...registering, ...looking, ...identifying, ...inspecting],
    seed: (db, dir) => {
      saveSettings(db, { 'llm.endpoint_identify.provider': 'gamma', 'llm.gamma.base_url': `${api.base}/scripted/v1` });
      writeFileSync(join(dir, 'packet-monitor-registered.json'), `\ufeff${kept}`);
    },
    env: { MEMORIA_PACKETMON_LOG_ROOT: work, MEMORIA_TSHARK_BIN: fakeTshark },
    watch: (_ports, servers) => ({ finish: () => (registeredFile(servers[0]) === registeredFile(servers[1]) ? [] : [`登録のファイル:\n${registeredFile(servers[0])}\n${registeredFile(servers[1])}`]) }),
    check: () => api.unpaired(),
    stop: () => { api.close(); rmSync(work, { recursive: true, force: true }); },
  };
}

const emptyRoot = () => {
  const work = mkdtempSync(join(tmpdir(), 'memoria-packets-'));
  mkdirSync(join(work, 'home', 'Document', 'Ars', 'PacketMonitor', 'logs'), { recursive: true });
  return work;
};
export const variants = [
  {
    name: 'nothing', seed: (db, dir) => { saveSettings(db, NO_CLAUDE); writeFileSync(join(dir, 'packet-monitor-registered.json'), '{壊れた'); },
    requests: [get('summary'), get('processes'), get('registered'), post('identify-with-ai', { target: 'LLM が失敗する' }), post('identify-process', { process: 'LLM が失敗する' }), inspect('no-tshark.test')],
    env: { MEMORIA_PACKETMON_LOG_ROOT: '/nonexistent', MEMORIA_TSHARK_BIN: '/nonexistent/tshark', HOME: '/nonexistent' },
  },
  {
    name: 'under-home',
    setup: async () => {
      const work = emptyRoot();
      return { requests: [get('summary')], env: { HOME: join(work, 'home') }, stop: () => rmSync(work, { recursive: true, force: true }) };
    },
  },
];
