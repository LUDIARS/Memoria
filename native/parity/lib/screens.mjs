// 画面 (/ui/*) への要求。ブラウザが送るのと同じ形で送り、開いた画面が出すはずの文を確かめる。
import { randomUUID } from 'node:crypto';

import { send } from './compare.mjs';

const encode = (value) => encodeURIComponent(String(value).replace(/\r?\n/g, '\r\n'));		// ブラウザは改行を CRLF で送る
/** 同じ名前がいくつもあるもの (選んだ行など) は、値を配列で書く */
const pairs = (form) => Object.entries(form).flatMap(([name, value]) => [value].flat().map((one) => [name, one]));

function multipart(form, files) {
  const boundary = `----memoria-${randomUUID()}`;
  const parts = pairs(form).map(([name, value]) => `--${boundary}\r\ncontent-disposition: form-data; name="${name}"\r\n\r\n${value}\r\n`);
  for (const [name, { filename, type, content }] of Object.entries(files)) {
    parts.push(`--${boundary}\r\ncontent-disposition: form-data; name="${name}"; filename="${filename}"\r\ncontent-type: ${type}\r\n\r\n`, content, '\r\n');
  }
  parts.push(`--${boundary}--\r\n`);
  return { type: `multipart/form-data; boundary=${boundary}`, body: Buffer.concat(parts.map((part) => Buffer.from(part))) };
}

function request(port, { path, form, files, from }) {
  const headers = { host: `localhost:${port}`, 'sec-fetch-site': 'same-origin', 'user-agent': 'parity', ...from && { referer: `http://localhost:${port}${from}` } };
  if (!form && !files) return { path, headers };
  const { type, body } = files ? multipart(form ?? {}, files)
    : { type: 'application/x-www-form-urlencoded', body: pairs(form).map(([name, value]) => `${encode(name)}=${encode(value)}`).join('&') };
  return { method: 'POST', path, body, headers: { ...headers, 'content-type': type, origin: `http://localhost:${port}` } };
}

const MAX_MOVES = 3;		// 共有 (/share → / → 画面) がいちばん長い

/**
 * 画面を開くか、フォームを送る。移る先があれば、そこも開く。見つけた違いを返す。
 *   path, form { 欄: 値 }, files { 欄: { filename, type, content } }, from (押したときに開いていた画面の番地)
 *   status: 最後に開いた画面の状態コード (省けば 200)
 *   shows / hides: 最後に開いた画面の HTML に、ある文 / 無い文
 */
export async function visitScreen(port, screen) {
  let response = await send(port, request(port, screen));
  for (let moves = 0; response.status === 303 && moves < MAX_MOVES; moves += 1) {
    const cookie = [response.headers['set-cookie'] ?? []].flat().map((one) => one.split(';')[0]).join('; ');
    const next = request(port, { path: response.headers.location });
    response = await send(port, { ...next, headers: { ...next.headers, ...cookie && { cookie } } });
  }
  const problems = [];
  if (response.status !== (screen.status ?? 200)) problems.push(`状態コードが ${response.status}`);
  for (const text of screen.shows ?? []) if (!response.body.includes(text)) problems.push(`出ていない文: ${text}`);
  for (const text of screen.hides ?? []) if (response.body.includes(text)) problems.push(`出ている文: ${text}`);
  return problems.length > 0 ? [`${problems.join('、')}\n${response.body.slice(Math.max(0, response.body.indexOf('<main'))).slice(0, Number(process.env.PARITY_SHOWN ?? 1500))}`] : [];
}

/** 画面を開くか、フォームを送るだけの要求 */
export const open = (path, more = {}) => ({ screen: { path, ...more } });
/** Node 版に送る API の要求と、C++ 版で同じことをする画面 */
export const both = (method, path, body, screen, note) => ({ method, path, body, screen, note });

/** 画面の領域の fixRow: 失敗の記録のうち、画面の番地のもの (Node 版には無い) を除く。その分ずれる番号も落とす。タスクを Actio から読めないときは、C++ 版だけが 502 */
export function fixRow(table, row) {
  if (table !== 'app_http_errors') return row;
  const { id, ...rest } = row;
  if (rest.path.startsWith('/ui/')) return null;
  return rest.path.startsWith('/api/tasks') && rest.status === 502 ? { ...rest, status: 500 } : rest;
}
