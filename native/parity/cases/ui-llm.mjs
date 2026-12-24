// 画面: LLM。記録のファイル・Genius・Concordia は llm-usage の偽物
import { both, fixRow, open } from '../lib/screens.mjs';
import { finished, setupWith } from './llm-usage.mjs';

const PAGE = '/ui/llm';
const REMAINING = `${PAGE}/remaining`;
const post = { x: '1' };
const day = (daysAgo) => new Date(Date.now() + 9 * 3_600_000 - daysAgo * 86_400_000).toISOString().slice(0, 10);
const remaining = (query, screen, api = query) => both('GET', `/api/llm-usage/remaining?${api}`, undefined, { path: `${REMAINING}?${query}`, ...screen });

const usual = [
  open(PAGE, { shows: ['最後に読んだ時刻', 'ログを更新', `data-load="${REMAINING}"`, '手元の道具'], hides: ['data-refresh="2"'] }),
  open(`${PAGE}?from=${day(140)}&to=${day(0)}&span=1d&start=2026-01-02T03%3A04`, { shows: ['unknown-model', '料金不明', '50 / 500 件表示中', '新しい 500 件までを出しています', `offset=50`, 'name="span" value="1d"', 'name="start" value="2026-01-02T03:04"', `data-load="${REMAINING}?from=${day(140)}&amp;to=${day(0)}&amp;span=1d&amp;start=2026-01-02T03%3A04"`, '手元の道具', '前の形の集計 1 行'] }),
  open(`${PAGE}?from=${day(140)}&to=${day(0)}&offset=450`, { shows: ['500 / 500 件表示中'], hides: ['もっと表示'] }), both('GET', '/api/llm-usage?from=2026-02-30', undefined, { path: `${PAGE}?from=2026-02-30`, status: 400, shows: ['id="failure"'] }),
  both('POST', '/api/llm-usage/sync', undefined, { path: `${PAGE}/sync`, form: post, shows: ['記録を読んでいます…', 'data-refresh="2"'], hides: ['ログを更新'] }), finished, open(PAGE, { shows: ['session', '子エージェント', 'Beta 二', 'claude-opus-5-5'], hides: ['data-refresh="2"'] }),
  remaining('span=3m&start=1970-01-01T09%3A01', { shows: ['3 ヶ月 (90 日)', 'value="3m" selected', 'value="1970-01-01T09:01"', '1/1 09:01', '記録はありません', 'Claude', 'Codex', 'start=1970-04-01T09%3A01', '直近を見る'] }, 'range=3m&from=60'),
  open(`${REMAINING}?start=x`, { shows: ['はじめの日時を読めません'] }), open(`${REMAINING}?start=2026-02-30T00%3A00`, { shows: ['はじめの日時を読めません'] }), open(`${REMAINING}?from=2026-01-01&to=2026-01-02`, { shows: ['name="from" value="2026-01-01"', '1 週間'] }),
  remaining('span=2w', { shows: ['契約の残りを出せません', '3m / 1m / 1w / 1d / 1h'] }, 'range=2w'), remaining('start=2999-01-01T00%3A00', { shows: ['契約の残りを出せません: 開始日時は現在以前'] }, 'range=1w&from=32472111600'),
];

export const setup = async () => ({ ...await setupWith({ requests: () => usual }), fixRow });
export const variants = [
  { name: 'empty', setup: async () => ({ ...await setupWith({ seeded: false, env: { CONCORDIA_URL: '', MEMORIA_CONCORDIA_URL: undefined }, requests: () => [
    open(PAGE, { shows: ['この期間の記録はありません', 'まだ数えていません', '週ごとの記録がたまります', '最後に読んだ時刻 —', '記録はまだありません'] }),
    both('GET', '/api/llm-usage/remaining?range=1w', undefined, { path: REMAINING, shows: ['契約の残りを出せません: Concordia の接続先'] }),
  ] }), fixRow }) },
];
