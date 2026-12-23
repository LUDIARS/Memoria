// 応答と DB を、時刻のような「毎回変わるもの」を除いて比べられる形にする。
import { request } from 'node:http';

const TIME = /\d{4}-\d{2}-\d{2}(?:T| )\d{2}:\d{2}:\d{2}(?:\.\d+)?Z?/g;
const NOW_WINDOW_MS = 120_000;

/** 今から 2 分以内の時刻だけを "<now>" にする。昔の時刻 (データの中身) はそのまま比べる。 */
export function maskNow(text) {
  return text.replace(TIME, (found) => {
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
  return new Promise((resolve, reject) => {
    const req = request({ host: '127.0.0.1', port, method, path, headers: { ...type, ...headers }, agent: false }, (res) => {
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
  server_events: () => true, // B4: 稼働の記録
  dev_throughput_daily: () => true, // D5: 起動時に GitHub へ聞く開発量。つながる端末でだけ行ができる
  app_settings: (row) => row.key === 'features.home_presence.migrated_gps_triggers', // C8: 在宅の判定
};

/** DB の全部の行 (表ごと)。名前と値の対の表は、書いた順に意味が無いので名前の順にする。 */
export function dumpRows(db) {
  const out = {};
  const tables = db.prepare("SELECT name FROM sqlite_schema WHERE type = 'table' AND name NOT LIKE 'sqlite_%' AND name NOT LIKE '%_fts%' ORDER BY name").all();
  for (const { name } of tables) {
    const rows = db.prepare(`SELECT * FROM "${name}"`).all().filter((row) => !NOT_PORTED[name]?.(row));
    if (name === 'app_settings') rows.sort((a, b) => (a.key < b.key ? -1 : 1));
    if (rows.length > 0) out[name] = rows.map((row) => maskNow(JSON.stringify(row)));
  }
  return out;
}
