// 応答と DB を、時刻のような「毎回変わるもの」を除いて比べられる形にする。
import { existsSync, readdirSync, readFileSync } from 'node:fs';
import { request } from 'node:http';
import { join } from 'node:path';

const TIME = /\d{4}-\d{2}-\d{2}(?:T| )\d{2}:\d{2}:\d{2}(?:\.\d+)?Z?/g;
// 保存した HTML のファイル名 (時刻 + 乱数)
const HTML_FILE = /\d{4}-\d{2}-\d{2}T\d{2}-\d{2}-\d{2}-\d{3}Z_[0-9a-z]*\.html/g;
const NOW_WINDOW_MS = 120_000;

/** 今から 2 分以内の時刻だけを "<now>" にする。昔の時刻 (データの中身) はそのまま比べる。乱数の入ったファイル名も伏せる。 */
export function maskNow(text) {
  return text.replace(HTML_FILE, '<html>').replace(TIME, (found) => {
    const at = Date.parse(found.includes('T') ? found : `${found.replace(' ', 'T')}Z`);
    return Math.abs(Date.now() - at) < NOW_WINDOW_MS ? '<now>' : found;
  });
}

// 接続の都合で付くもの。x-request-id は Portus が足す
const IGNORED_HEADERS = new Set(['date', 'connection', 'keep-alive', 'transfer-encoding', 'x-request-id', 'content-length', 'last-modified']);

/** fetch はパスを直してしまうので、書いたとおりに送る。 */
export function send(port, { method = 'GET', path, headers = {}, body }) {
  const payload = body === undefined ? undefined : typeof body === 'string' || Buffer.isBuffer(body) ? body : JSON.stringify(body);
  const type = payload !== undefined && typeof body === 'object' && !Buffer.isBuffer(body) ? { 'content-type': 'application/json' } : {};
  // 付けないと、Node は DELETE の本文の長さを書かずに送る (ブラウザは書く)
  const length = payload === undefined ? {} : { 'content-length': Buffer.byteLength(payload) };
  return new Promise((resolve, reject) => {
    const req = request({ host: '127.0.0.1', port, method, path, headers: { ...type, ...length, ...headers }, agent: false }, (res) => {
      const chunks = [];
      res.on('data', (chunk) => chunks.push(chunk));
      res.on('error', reject);
      res.on('end', () => {
        const bytes = Buffer.concat(chunks);
        const kept = Object.entries(res.headers).filter(([name]) => !IGNORED_HEADERS.has(name)).sort(([a], [b]) => (a < b ? -1 : 1));
        resolve({
          status: res.statusCode,
          headers: Object.fromEntries(kept),
          body: bytes.toString('utf8'),
        });
      });
    });
    req.on('error', reject);
    req.end(payload);
  });
}

// まだ C++ 版に移していない常駐処理が、起動と停止のときに書く行。その段が済んだら消す
const NOT_PORTED = {
  dev_throughput_daily: () => true, // D5: 起動時に GitHub へ聞く開発量。つながる端末でだけ行ができる
  app_settings: (row) => row.key === 'features.home_presence.migrated_gps_triggers', // C8: 在宅の判定
};

/** 本体が起動のときに自分で書く行の、プロセスの番号だけを伏せる。 */
const maskOwnPid = (table, row) => (table === 'server_events' && row.type === 'start' ? { ...row, details_json: row.details_json.replace(/"pid":\d+/, '"pid":0') } : row);

/** 位置の行は、起動して 5 秒後から場所の名前を調べた時刻 (秒) が入る。今のものだけを伏せる。 */
const maskResolvedAt = (table, row) => (table === 'gps_locations' && Math.abs(Date.now() - row.place_resolved_at * 1000) < NOW_WINDOW_MS ? { ...row, place_resolved_at: '<now>' } : row);

/** data の中のディレクトリにあるファイルの中身。名前には乱数が入るので、中身の順に並べる。 */
export function dumpFiles(dir) {
  return existsSync(dir) ? readdirSync(dir).map((name) => readFileSync(join(dir, name), 'utf8')).sort() : [];
}

/** 名前に乱数が入らないファイルの、名前と中身。書いた時刻は伏せる。 */
export function dumpNamedFiles(dir) {
  return existsSync(dir) ? readdirSync(dir).sort().map((name) => [name, maskNow(readFileSync(join(dir, name), 'utf8'))]) : [];
}

/** DB の全部の行 (表ごと)。名前と値の対の表は、書いた順に意味が無いので名前の順にする。fix(表, 行) は、比べる前に行を直す。 */
export function dumpRows(db, fix = (_table, value) => value) {
  const out = {};
  const tables = db.prepare("SELECT name FROM sqlite_schema WHERE type = 'table' AND name NOT LIKE 'sqlite_%' AND name NOT LIKE '%_fts%' ORDER BY name").all();
  for (const { name } of tables) {
    const rows = db.prepare(`SELECT * FROM "${name}"`).all().filter((row) => !NOT_PORTED[name]?.(row));
    if (name === 'app_settings') rows.sort((a, b) => (a.key < b.key ? -1 : 1));
    if (rows.length > 0) out[name] = rows.map((value) => maskNow(JSON.stringify(fix(name, maskResolvedAt(name, maskOwnPid(name, value))))));
  }
  return out;
}
