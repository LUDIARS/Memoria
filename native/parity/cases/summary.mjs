// ブックマークの要約: 起動したときに途中だった分を積み直して作る。返事は、保存した HTML に書いた印で決める (lib/fake-llm-api.mjs)
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

import { replyMark, startFakeApi } from '../lib/fake-llm-api.mjs';

const REPLIES = [
  ['普通', { summary: ' 要約の文 ', categories: [' 技術 ', '', 5, '技術', 'あ', 'い', 'う'] }],
  ['囲みつき', '```json\n{"summary":"囲みの中","categories":["x"]}\n```'],
  ['要約が空', { summary: ' ', categories: ['x'] }],
  ['分類が無い', { summary: 'x', categories: 'x' }],
  ['JSON でない', `すみません${'。'.repeat(600)}`],
  ['配列', '[1]'],
  ['空の返事', ''],
];
const html = (reply) => `<!doctype html><html><head><title>t</title><style>x{}</style></head><body><p>${replyMark(reply)}</p>\n\n\n\n<p>本文\t\t &amp; 続き</p><script>x</script>${'長い本文😀\n'.repeat(6000)}</body></html>`;

function seedWith(api) {
  return (db, dir) => {
    mkdirSync(join(dir, 'html'), { recursive: true });
    db.exec(`INSERT INTO app_settings (key, value) VALUES ('llm.summarize.provider', 'gamma'), ('llm.gamma.base_url', '${api.base}/scripted/v1')`);
    const add = db.prepare(`INSERT INTO bookmarks (id, url, title, html_path, summary, status, error, created_at, updated_at) VALUES (?, ?, ?, ?, ?, ?, NULL, ?, '2025-01-01 00:00:00')`);
    // 前の要約と分類は、できるものにだけ付けておく。失敗したとき、C++ 版は残し、Node 版は消す (tests/summary_jobs_test.cpp で見る)
    REPLIES.forEach(([title, reply], index) => {
      const id = index + 1;
      writeFileSync(join(dir, 'html', `${id}.html`), html(reply));
      // 積み直す順は、番号ではなく作った順
      add.run(id, `https://a.test/${id}?q=日本語`, title, `${id}.html`, index < 2 ? '前の要約' : null, 'pending', `2025-01-${String(20 - index).padStart(2, '0')} 00:00:00`);
    });
    add.run(100, 'https://a.test/done', '済んだもの', '1.html', '前の要約', 'done', '2025-01-01 00:00:00');
    add.run(101, 'https://a.test/gone', 'ファイルが無い', 'gone.html', null, 'pending', '2025-01-01 00:00:00');
    db.exec("INSERT INTO bookmark_categories (bookmark_id, category) VALUES (1, '手で付けた'), (100, '残る')");
  };
}

const finished = { path: '/api/queue', note: '全部終わるまで待つ', until: (body) => body.depth === 0 };
// 時刻だけを伏せて、題名・URL・失敗の文を比べる。JSON の部品が違うので、読めなかった理由の文は比べない
const maskReason = (text) => text.replace(/(parse Claude output as JSON: )(?!Unexpected end).*?(?=(?:\\n|\n)Raw \(first)/gs, '$1<理由>');

export const notices = true;
export async function setup() {
  const api = await startFakeApi();
  return {
    seed: seedWith(api),
    fixRow: (_table, row) => Object.fromEntries(Object.entries(row).map(([key, value]) => [key, key === 'error' && value ? maskReason(value) : value])),
    requests: [
      finished,
      { path: '/api/bookmarks?sort=created_asc', rewrite: maskReason },
      { method: 'POST', path: '/api/bookmarks/100/resummarize', mask: ['queueDepth'] },
      { method: 'POST', path: '/api/bookmarks/999/resummarize' },
      finished,
      { path: '/api/queue/items', rewrite: (text) => maskReason(text).replace(/"(enqueuedAt|startedAt|finishedAt)":\d+/g, '"$1":0') },
      { path: '/api/bookmarks/100' },
    ],
    check: api.unpaired,
    stop: async () => api.close(),
  };
}

// 5 件溜まるごとに、まとめて知らせる。残りの 1 件は、比べている間には届かない
const TITLES = ['一つ目', '', `長い題名${'あ'.repeat(70)}`, `${'x'.repeat(59)}😀`, '改行の\n入った題名', '残り'];
export const variants = [{
  name: 'notices',
  setup: async () => {
    const api = await startFakeApi();
    return {
      seed: (db, dir) => {
        mkdirSync(join(dir, 'html'), { recursive: true });
        db.exec(`INSERT INTO app_settings (key, value) VALUES ('llm.summarize.provider', 'gamma'), ('llm.gamma.base_url', '${api.base}/scripted/v1')`);
        const add = db.prepare("INSERT INTO bookmarks (id, url, title, html_path, status, created_at) VALUES (?, ?, ?, ?, 'pending', ?)");
        TITLES.forEach((title, index) => {
          writeFileSync(join(dir, 'html', `${index}.html`), `<p>${replyMark({ summary: `要約 ${index}`, categories: ['x'] })}</p>`);
          add.run(index + 1, `https://a.test/${index}`, title, `${index}.html`, `2025-01-01 00:00:0${9 - index}`);
        });
      },
      requests: [finished], check: api.unpaired, stop: async () => api.close(),
    };
  },
}];
