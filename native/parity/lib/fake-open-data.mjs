// ブリーフィングの材料と運行情報の相手 (鉄道の遅れ・空気質・地震・気象庁・Yahoo! 路線情報・Open-Meteo) と、Hora の代わり
import { once } from 'node:events';
import { createServer } from 'node:http';
import { text } from 'node:stream/consumers';

import { callDifferences } from './fake-actio.mjs';

const BASES = {
  MEMORIA_TRAIN_DELAY_BASE: 'trains', MEMORIA_AIR_QUALITY_BASE: 'air', MEMORIA_P2PQUAKE_BASE: 'quakes', MEMORIA_JMA_BASE: 'warnings', MEMORIA_YAHOO_TRANSIT_BASE: 'rail', MEMORIA_OPEN_METEO_BASE: 'weather',
};
const COMPARED_HEADERS = { trains: ['user-agent'], rail: ['user-agent', 'accept'], hora: ['content-type'] };

/** answers は { 相手: [返事, ...] }。聞かれるたびに次の返事を出し、最後まで来たら先頭へ戻る。返事は JSON にする値か { status, text, headers } */
export async function startOpenData(answers) {
  const calls = [];
  const asked = {};
  const server = createServer(async (req, res) => {
    const name = req.url.split('/')[1];
    const body = await text(req);
    // Hora が聞く文の頭には、いまの時刻が入る
    calls.push({ name, method: req.method, path: req.url, headers: (COMPARED_HEADERS[name] ?? []).map((header) => req.headers[header]), body: body.replace(/ブリーフィング（\d\d:\d\d）/, 'ブリーフィング（<HH:MM>）') });
    const list = answers[name] ?? [{ status: 404, text: '' }];
    const turn = asked[name] ?? 0;
    asked[name] = turn + 1;
    const answer = list[turn % list.length];
    if (answer === 'hang up') { req.socket.destroy(); return; }
    const { status = 200, text: reply = JSON.stringify(answer), headers } = answer?.text === undefined ? {} : answer;
    res.writeHead(status, { 'content-type': 'application/json', ...headers }).end(reply);
  });
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return { calls, base: `http://127.0.0.1:${server.address().port}`, stop: () => new Promise((resolve) => { server.close(resolve); server.closeAllConnections(); }) };
}

const inOrder = (calls) => calls.toSorted((a, b) => (JSON.stringify(a) < JSON.stringify(b) ? -1 : 1));

/** 返事の順番を持つので、両方の本体に 1 つずつ立てる。setup の戻り値として使える形 */
export async function startOpenDataPair(answers) {
  const pair = [await startOpenData(answers), await startOpenData(answers)];
  return {
    pair,
    envs: pair.map(({ base }) => Object.fromEntries(Object.entries(BASES).map(([name, path]) => [name, `${base}/${path}`]))),
    check: () => callDifferences(...pair.map(({ calls }) => inOrder(calls))),
    stop: async () => { await Promise.all(pair.map((one) => one.stop())); },
  };
}
