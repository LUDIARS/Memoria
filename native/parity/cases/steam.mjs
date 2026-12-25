// Steam で遊んだ時間の控え。API・この PC のファイル・ストアから引く名前。相手は全部偽
import { once } from 'node:events';
import { mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { tmpdir } from 'node:os';
import { join } from 'node:path';

const shim = new URL('../fixtures/steam-shim.mjs', import.meta.url).href;

const PLAYED = {
  ok: { response: { total_count: 9, games: [
    { appid: 10, name: 'API のゲーム', playtime_2weeks: 30, playtime_forever: 100, img_icon_url: 'abc' }, { appid: 20, name: 'appid:20', playtime_2weeks: '5' }, { appid: '30', name: 'x' }, { appid: 40 }, { appid: 730, name: 'appid:730', playtime_forever: 0 },
  ] } },
  none: { response: {} },
  odd: { response: { games: {} } },
};
const STORE = {
  10: { 10: { success: true, data: { name: 'ストアの名前', type: 'dlc' } } },
  20: { 20: { success: true, data: { name: '引いた名前', type: 'demo', header_image: 'https://img.test/20.jpg', short_description: '短い説明' } } },
  100: { 100: { success: true, data: { name: '道具', type: 'tool' } } },
  200: { 200: { success: false } }, 300: {}, 400: { 400: { success: true } }, 500: { 500: { success: true, data: { name: '' } } }, 600: 'broken', 730: { 730: { success: true, data: { name: '型なし', type: 5, header_image: 5 } } },
};

async function startSteam(scene) {
  const received = [];
  const server = createServer((req, res) => {
    received.push(JSON.stringify([req.method, req.url, req.headers.accept]));
    const url = new URL(req.url, 'http://steam.test');
    const answer = url.pathname.startsWith('/web/') ? PLAYED[scene] : STORE[url.searchParams.get('appids')];
    res.writeHead(answer ? 200 : 503, { 'content-type': 'application/json' });
    res.end(answer === 'broken' ? '{' : JSON.stringify(answer ?? {}));
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  const base = `http://127.0.0.1:${server.address().port}`;
  return {
    env: { MEMORIA_STEAM_API_BASE: `${base}/web`, MEMORIA_STEAM_STORE_BASE: `${base}/store`, NODE_OPTIONS: `--import ${shim}` },
    check: () => [...new Set(received)].filter((key) => received.filter((other) => other === key).length % 2 !== 0).map((key) => `片方にだけ届いた: ${key}`),
    stop: () => new Promise((resolve) => { server.close(resolve); server.closeAllConnections(); }),
  };
}

const app = (id, fields) => `"${id}"\n{\n${Object.entries(fields).map(([key, value]) => `\t"${key}"\t\t"${value}"`).join('\n')}\n}\n`;
const config = (apps, [software, appsKey] = ['Software', 'apps']) => `// 注釈 "x"\n"UserLocalConfigStore"\n{\n"broadcast" { "Permissions" "1" }\n"${software}" { "Valve" { "Steam" {\n"${appsKey}"\n{\n${apps}}\n} } }\n}\n`;
const manifest = (id, name) => `"AppState"\n{\n\t"appid"\t\t"${id}"\n\t"name"\t\t"${name}"\n\t"UserConfig" { }\n}\n`;

function makeSteamDir(files) {
  const dir = mkdtempSync(join(tmpdir(), 'memoria-steam-'));
  for (const [name, text] of Object.entries(files)) {
    mkdirSync(join(dir, name, '..'), { recursive: true });
    if (text !== null) writeFileSync(join(dir, name), text);
  }
  return dir;
}
export const LIBRARY = {
  'userdata/222/config/localconfig.vdf': config(app(300, { Playtime: 5, LastPlayed: 0 }) + app(100, { playtime: 90, PLAYTIME2WKS: 12, lastplayed: 1900000000 }) + app(200, { Playtime: 'x', LastPlayed: 1700000500 }), ['software', 'Apps']),
  'userdata/111/config/localconfig.vdf': config(app(400, { Playtime: 1 }) + app(100, { Playtime: 60, Playtime2wks: 20, LastPlayed: 1690000000 }) + app(20, { Playtime2wks: 9 }) + app(600, { LastPlayed: 1800000000 }) + app('x', { Playtime: 5 }) + app(500, { Playtime: 3 }) + '"700" "文字"\n' + app(730, { Playtime: 0, LastPlayed: 0 }) + app(10, { Playtime: 2 }) + app(10, { Playtime: 4 })),
  'userdata/333/config/localconfig.vdf': '"UserLocalConfigStore" { "Software" "x" }',
  'userdata/444/config/other.vdf': 'x',
  'userdata/anonymous/config/localconfig.vdf': config(app(999, { Playtime: 5 })),
  'steamapps/appmanifest_100.acf': manifest(100, '入っている \\"ゲーム\\" 日本語'),
  'steamapps/APPMANIFEST_300.ACF': manifest(300, 'C:\\\\名前'),
  'steamapps/appmanifest_400.acf': '"AppState" { "name" { } }', 'steamapps/appmanifest_x.acf': manifest(500, 'x'), 'steamapps/libraryfolders.vdf': 'x',
};

const sample = { method: 'POST', path: '/api/activity/steam/sample-now' };
const maskReason = (text) => text.replace(/(steam api: )[^"]*/g, '$1<理由>');
const resolve = { method: 'POST', path: '/api/activity/steam/resolve-now' };
const recent = { path: '/api/activity/steam/recent' };
/** 裏で名前を引き終わるまで。新しい行から引くので、数えられるもの (100 と 10) を、いちばん最近遊んだことにしてある */
export const named = (count) => ({ path: '/api/activity/applications', note: `ストアの名前が ${count} 個入るまで待つ`, until: (body) => body.items.length === count });
/** 引けない番号が残るときは数で待てないので、全部を試し終わるだけの間を置く (1 つに 0.6 秒) */
const triedAll = () => {
  let deadline = 0;
  return { path: '/api/server/info', mask: ['port', 'extension_url', 'data_dir'], note: '引けない番号を試し終わるまで', until: () => { deadline ||= Date.now() + 6000; return Date.now() > deadline; } };
};
const account = "('steam.web_api_key', ' k&y '), ('steam.steam_id', '7656')";
const settings = (values) => (db) => db.exec(`INSERT INTO app_settings (key, value) VALUES ${values}`);

export function scene({ web = 'ok', files, requests, seed = () => {}, home, countsRequests = true }) {
  return async () => {
    const steam = await startSteam(web);
    const dir = makeSteamDir(files ?? {});
    return {
      seed, requests: requests.map((item) => ({ rewrite: maskReason, ...item })),
      env: { ...steam.env, ...(home ? { HOME: dir } : { MEMORIA_STEAM_DIR: files ? dir : join(dir, 'none'), HOME: dir }) },
      check: countsRequests ? steam.check : undefined, stop: async () => { await steam.stop(); rmSync(dir, { recursive: true, force: true }); },
    };
  };
}

export const setup = scene({ files: LIBRARY, requests: [recent, resolve, sample, named(2), recent, sample, triedAll(), recent] });
export const variants = [
  { name: 'api', setup: scene({ files: LIBRARY, seed: settings(account), requests: [sample, named(3), recent, { path: '/api/activity/games' }] }) },
  { name: 'api-none', setup: scene({ web: 'none', files: LIBRARY, seed: settings(account), requests: [sample, recent] }) },
  { name: 'api-fails', setup: scene({ web: 'fails', files: LIBRARY, seed: settings(account), requests: [{ ...sample, intended: (json) => ({ ...json, apiError: 'steam api 503' }) }, named(2), recent] }) },
  { name: 'api-odd', setup: scene({ web: 'odd', seed: settings(account), requests: [sample, recent] }) },
  { name: 'nothing', setup: scene({ requests: [sample, resolve, recent] }) },
  { name: 'nothing-api-fails', setup: scene({ web: 'fails', seed: settings(account), requests: [sample] }) },
  { name: 'no-userdata', setup: scene({ files: { 'steamapps/x': 'x' }, requests: [sample] }) },
  { name: 'no-accounts', setup: scene({ files: { 'userdata/abc/x': 'x' }, requests: [sample] }) },
  { name: 'userdata-is-file', setup: scene({ files: { userdata: 'x' }, requests: [sample] }) },
  { name: 'home', setup: scene({ home: true, files: Object.fromEntries(Object.entries(LIBRARY).map(([name, text]) => [`.local/share/Steam/${name}`, text])), requests: [sample, named(2), recent] }) },
  {
    name: 'resolve',
    setup: scene({
      seed: (db) => {
        const add = db.prepare("INSERT INTO steam_activity (sampled_at, appid, name) VALUES ('2026-03-05 00:00:00', ?, ?)");
        for (const id of [20, 200, 300, 400, 500, 600, 900, 100, 0, -1, 730, 10, 11]) add.run(id, id === 100 ? '前の名前' : `appid:${id}`);
        const cache = db.prepare("INSERT INTO steam_apps_cache (appid, name, fetched_at, not_found) VALUES (?, ?, datetime('now', ?), ?)");
        cache.run(10, '済み', '-30 days', 0); cache.run(11, null, '-6 days', 1); cache.run(200, null, '-8 days', 1);
        db.exec("INSERT INTO applications (process_name, name, kind, description, user_edited, status) VALUES ('steam:20', '手で直した', 'work', 'd', 1, 'done'), ('steam:100', '前', 'game', '残る説明', 0, 'pending')");
      },
      requests: [resolve, resolve, recent, { path: '/api/activity/applications' }],
    }),
  },
  { name: 'at-start', setup: scene({ files: LIBRARY, seed: settings("('features.activity.steam.enabled', '1')"), requests: [named(2), recent], countsRequests: false }) }, // Node 版は、起動のときだけ同じ番号を 2 度ずつ引く
];
