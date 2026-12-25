// 裏の仕事が終わるのを待つ要求と、待ち行列や失敗の文の、毎回変わる所の伏せ方
const TIMES = /"(enqueuedAt|startedAt|finishedAt)":\d+/g;
const UNREADABLE = /(claude output as JSON: )(?!Unexpected end)(?:(?!\\nRaw: )(?:\\.|[^"\\]))*(\\nRaw: (?:\\.|[^"\\]){0,40})(?:\\.|[^"\\])*/g;

/** JSON が読めなかった理由の文は部品の違いで変わる。文の長さも変わって後ろの切れ目がずれるので、返事は頭だけを比べる。 */
export const maskUnreadable = (json) => json.replace(UNREADABLE, '$1<理由>$2');
export const maskRow = (row) => JSON.parse(maskUnreadable(JSON.stringify(row)));

// Node 版は 1 日分の日記を 4 つの仕事に分けて積み、C++ 版は 1 つで積む (段ごとの様子はチェーンで見せる)。
// どちらも 1 日 1 行にまとめて比べる。Node 版の履歴は 50 行で切れるので、新しいほうの 12 日分まで
const DAY_STAGES = 4;
const DAYS_IN_HISTORY = 12;
function oneRowPerDay(rows) {
  const days = [];
  for (let at = 0; at < rows.length; at += rows[at].kind === 'diary' ? 1 : DAY_STAGES) {
    const jobs = rows.slice(at, rows[at].kind === 'diary' ? at + 1 : at + DAY_STAGES);
    const failed = jobs.find(({ status }) => status === 'error');
    days.push({ date: rows[at].date, status: (failed ?? rows[at]).status, error: (failed ?? rows[at]).error });
  }
  return days.slice(0, DAYS_IN_HISTORY);
}
function withDiaryDays(json) {
  const queues = JSON.parse(json);
  if (queues.diary?.history) queues.diary.history = oneRowPerDay(queues.diary.history);
  return JSON.stringify(queues);
}

/** 全部の待ち行列が空になるまで待ち、終わった仕事の見出しを比べる。 */
export const allJobsDone = {
  path: '/api/queue/items', note: '全部終わるまで待つ', until: (queues) => Object.values(queues).every((queue) => !queue?.depth),
  rewrite: (json) => withDiaryDays(maskUnreadable(json).replace(TIMES, '"$1":0')),
};
