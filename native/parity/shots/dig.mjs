// 見比べる画像の材料: ディグる・キュー。中身は全部、作り物
const TOPICS = [
  ['WebGPU の readback を速くする', 'WebGPU の描画', 'WebGPU の readback と staging buffer', 'mapAsync を待つ間に staging buffer を使い回すと、readback の待ちが減る。compute pass との同期が要る。', ['readback', 'staging buffer', '同期', 'compute shader']],
  ['compute shader の並列化', 'WebGPU の描画', 'compute shader の workgroup の決め方', 'workgroup の大きさは GPU ごとに違う。dispatch の数と storage buffer の並びで、処理の速さが変わる。', ['compute shader', 'workgroup', 'storage buffer', '最適化']],
  ['バッファの割り当て方', 'WebGPU の描画', 'バッファの割り当てとメモリ', 'storage buffer と staging buffer を分け、メモリの断片化を避ける。Vulkan の実装も参考になる。', ['メモリ', 'storage buffer', 'Vulkan', '最適化']],
  ['ジョブシステムの設計', 'ゲームエンジン', 'ジョブシステムの設計', 'ワーカーの数と待ち行列の持ち方、同期の減らし方。', ['ジョブ', '同期']],
  ['SQLite の全文検索', '', 'SQLite の FTS5 と日本語', '日本語は trigram で索引を作る。', ['SQLite', '全文検索']],
];
const word = (name, weight, kept = true) => ({ word: name, weight, sources: 2, kept, reason: kept ? '' : '話の中心から遠い' });

export function seed(db) {
  const dig = db.prepare('INSERT INTO dig_sessions (id, query, theme, status, result_json, preview_json, raw_results_json, created_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?)');
  const sources = [...TOPICS, ...TOPICS.slice(0, 3)].map(([, , title, snippet, topics], index) => ({ url: `https://example.test/articles/${index + 1}`, title: index > 4 ? `${title} (続き)` : title, snippet, topics }));
  const result = JSON.stringify({ query: 'q', summary: '**staging buffer を 3 本ほど使い回し**、`mapAsync` の完了を 1〜2 フレーム遅らせて受け取るのが、いまの定番。\n\n- 書き込みと読み出しの buffer を分ける\n- workgroup の大きさは、実機で測って決める', sources: sources.slice(0, 8) });
  TOPICS.forEach(([query, theme], index) => dig.run(index + 1, query, theme, 'done', result, null, null, `2026-12-2${index} 0${index}:30:00`));
  const found = sources.slice(0, 4).map(({ url, title, snippet }) => ({ url, title, snippet, domain: 'example.test' }));
  dig.run(6, 'WebGPU の timestamp query の使い方', 'WebGPU の描画', 'pending', null, JSON.stringify({ ai_overview: 'timestamp query は、GPU の処理時間を測るための機能です。ブラウザによっては精度が丸められます。', results: found.slice(0, 2) }), JSON.stringify({ engine: 'duckduckgo', results: found }), '2026-12-24 01:00:00');
  const cloud = db.prepare("INSERT INTO word_clouds (id, origin, origin_dig_id, parent_cloud_id, parent_word, label, status, result_json, created_at) VALUES (?, 'dig', ?, ?, ?, ?, 'done', ?, '2026-12-22 00:00:00')");
  const words = ['staging buffer', 'readback', 'compute shader', 'workgroup', '同期', 'storage buffer', 'メモリ', '最適化', 'mapAsync', 'dispatch', 'Vulkan', '断片化', 'GPU', '並列化'];
  const cloudResult = (from) => JSON.stringify({ summary: '読み出しの待ちを減らす工夫と、計算の並べ方が話の中心。', words: [...words.slice(from).map((name, index) => word(name, 100 - index * 7)), word('ブラウザの歴史', 12, false), word('広告', 5, false)] });
  [[1, 1, null, null, 'WebGPU の readback を速くする'], [2, 2, 1, 'compute shader', 'compute shader の並列化'], [3, 3, 1, 'compute shader', 'バッファの割り当て方'], [4, 4, 1, '同期', 'ジョブシステムの設計'], [5, 5, 2, 'workgroup', 'SQLite の全文検索']]
    .forEach(([id, digId, parent, parentWord, label], index) => cloud.run(id, digId, parent, parentWord, label, cloudResult(index)));
}

export const pages = [
  { name: 'dig', path: '/ui/dig?open=1', clicks: ['.tab[data-tab="dig"]', '.dig-history-item[data-id="1"]'] },
  { name: 'dig-pending', path: '/ui/dig?open=6', clicks: ['.tab[data-tab="dig"]', '.dig-history-item[data-id="6"]'] },
  { name: 'dig-cloud', path: '/ui/dig?cloud=2' },
  { name: 'queue', path: '/ui/queue', clicks: ['.tab[data-tab="queue"]'] },
];
