// 裏の仕事が終わるのを待つ要求と、待ち行列や失敗の文の、毎回変わる所の伏せ方
const TIMES = /"(enqueuedAt|startedAt|finishedAt)":\d+/g;
const UNREADABLE = /(claude output as JSON: )(?!Unexpected end)(?:(?!\\nRaw: )(?:\\.|[^"\\]))*(\\nRaw: (?:\\.|[^"\\]){0,40})(?:\\.|[^"\\])*/g;

/** JSON が読めなかった理由の文は部品の違いで変わる。文の長さも変わって後ろの切れ目がずれるので、返事は頭だけを比べる。 */
export const maskUnreadable = (json) => json.replace(UNREADABLE, '$1<理由>$2');
export const maskRow = (row) => JSON.parse(maskUnreadable(JSON.stringify(row)));

/** 全部の待ち行列が空になるまで待ち、終わった仕事の見出しを比べる。 */
export const allJobsDone = {
  path: '/api/queue/items', note: '全部終わるまで待つ', until: (queues) => Object.values(queues).every((queue) => !queue?.depth),
  rewrite: (json) => maskUnreadable(json).replace(TIMES, '"$1":0'),
};
