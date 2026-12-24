// 見比べる画像の材料: ログ (軌跡のほか)。中身は全部、作り物
const HOUR_MS = 3_600_000;
const at = (hoursAgo) => new Date(Date.now() - hoursAgo * HOUR_MS).toISOString();
const day = (daysAgo) => new Date(Date.now() - daysAgo * 24 * HOUR_MS + 9 * HOUR_MS).toISOString().slice(0, 10);
/** 今日の 0 時を過ぎてからの記録になるように、何時間か前を、今日のうちに収める */
const today = (index) => new Date(Date.parse(`${day(0)}T00:00:00+09:00`) + (index + 1) * 60_000).toISOString();

function events(db) {
  const add = db.prepare('INSERT INTO activity_events (kind, occurred_at, source, ref_id, content, metadata_json) VALUES (?, ?, ?, ?, ?, ?)');
  const commits = [['sample/engine', '描画の割り当てを直す'], ['sample/engine', '影の計算をまとめる\n\n半分の解像度で計算して、あとで広げる。'], ['sample/engine', '試験を足す'], ['sample/notes', '読書の記録を足す']];
  commits.forEach(([repo, text], index) => add.run('git_commit', today(index), repo, `a1b2c3d4e5f${index}`, text, JSON.stringify({ branch: index === 1 ? 'feat/shadow' : 'main', author: '見本 太郎' })));
  const long = '影の計算を半分の解像度に落として、あとから広げる形にしたい。'.repeat(12);
  ['割り当ての一覧を表にして', long, '試験が落ちるわけを調べて', '名前をそろえて'].forEach((text, index) => {
    for (const kind of ['claude_code_prompt', 'codex_prompt', 'gemini_prompt']) add.run(kind, today(index), kind === 'claude_code_prompt' ? 'PC' : null, `${kind}-${index}`, text, JSON.stringify({ cwd: 'C:/work/sample-engine', branch: 'main' }));
  });
  db.prepare("INSERT INTO external_chat_messages (source, role, content, metadata_json, received_at) VALUES ('gemini-web', 'assistant', ?, ?, ?)")
    .run('A は速く、B は扱いやすい。\n小さい規模なら B で足りる。', JSON.stringify({ title: '2 つの方式の比べ', url: 'https://gemini.example.test/1', kind: 'research' }), today(1).replace('T', ' ').slice(0, 19));
}

function browsing(db) {
  const visit = db.prepare('INSERT INTO page_visits (url, title, first_seen_at, last_seen_at, visit_count) VALUES (?, ?, ?, ?, ?)');
  [['docs.example.test/shadow', '影の描き方', 4], ['docs.example.test/memory', 'メモリの割り当て', 1], ['blog.example.test/2026', '今年に読んだ本', 2], ['shop.example.test/item', 'キーボード', 1]].forEach(([url, title, count], index) => {
    const seen = today(index).replace('T', ' ').slice(0, 19);
    visit.run(`https://${url}`, title, seen, seen, count);
  });
  db.exec("INSERT INTO bookmarks (id, url, title, html_path, status, created_at, updated_at) VALUES (1, 'https://docs.example.test/shadow', '影の描き方', '', 'done', '2026-12-01 00:00:00', '2026-12-01 00:00:00')");
  db.exec("INSERT INTO domain_catalog (domain, site_name, status) VALUES ('docs.example.test', '見本ドキュメント', 'done')");
  const dig = db.prepare("INSERT INTO dig_sessions (query, status, result_json, created_at) VALUES (?, ?, ?, ?)");
  dig.run('影を速く描く方法', 'done', JSON.stringify({ summary: '半分の解像度で計算し、深度を見ながら広げる。', sources: [{ url: 'https://a.example.test/', title: 'a' }, { url: 'https://b.example.test/', title: 'b' }] }), today(2).replace('T', ' ').slice(0, 19));
  dig.run('見つからなかった語', 'error', null, today(3).replace('T', ' ').slice(0, 19));
}

function usage(db) {
  db.exec("INSERT OR REPLACE INTO app_settings (key, value) VALUES ('features.activity.app_sampling.enabled', '1'), ('features.activity.steam.enabled', '1')");
  const app = db.prepare("INSERT INTO applications (process_name, name, kind, status) VALUES (?, ?, ?, 'done')");
  const sample = db.prepare('INSERT INTO app_samples (sampled_at, process_name, sample_interval_sec) VALUES (?, ?, 30)');
  for (const [process, name, kind, count] of [['Code', 'エディタ', 'work', 130], ['chrome', 'ブラウザ', 'browser', 60], ['Chat', '会話', 'messaging', 22], ['SampleGame', '見本のゲーム', 'game', 40]]) {
    app.run(process, name, kind);
    for (let index = 0; index < count; index += 1) sample.run(today(index % 50), process);
  }
  const steam = db.prepare('INSERT INTO steam_activity (sampled_at, appid, name, playtime_2weeks_min, playtime_forever_min) VALUES (?, ?, ?, ?, ?)');
  steam.run(today(1), 10, '見本の冒険', 340, 6200); steam.run(today(1), 11, '見本のパズル', null, 95);
  const event = db.prepare('INSERT INTO server_events (type, occurred_at, ended_at, duration_ms, details_json) VALUES (?, ?, ?, ?, ?)');
  event.run('start', today(0), null, null, '{"pid":1234}'); event.run('downtime', today(1), today(20), 1_140_000, '{"reason":"inferred from heartbeat gap"}');
  const failure = db.prepare('INSERT INTO app_http_errors (occurred_at, method, path, status) VALUES (?, ?, ?, ?)');
  failure.run(at(1), 'GET', '/api/weather/today', 502); failure.run(at(2), 'POST', '/api/bookmarks/from-url', 400);
}

function spending(db) {
  const add = db.prepare(`INSERT INTO sensitive_spending_logs (id, privacy_class, retention_scope, llm_relay_scope, source_service, source_kind, occurred_on, occurred_at, amount, currency, place_name, google_maps_url, payment_json, items_json, purchase_category, source_refs_json, source_updated_at, synced_at)
    VALUES (?, 'sensitive.financial_location', 'local_only', 'diary_only', 'quaestor', ?, ?, ?, ?, 'JPY', ?, ?, ?, ?, ?, '{"transaction_id":null,"receipt_ids":[]}', '2026-12-01T00:00:00Z', '2026-12-01T00:00:00Z')`);
  const shops = [['見本スーパー', 'food', 2480], ['見本書店', 'toy', 1980], ['喫茶見本', 'food', 620], ['動画の見本', 'undetermined', 990], ['見本の服屋', 'clothing', 8800]];
  for (let index = 0; index < 40; index += 1) {
    const [name, category, amount] = shops[index % shops.length];
    const isReceipt = index % 2 === 0;
    const daysAgo = Math.floor(index / 4) * 6;
    add.run(`r${index}`, isReceipt ? 'receipt' : 'transaction', day(daysAgo), daysAgo === 0 ? today(index) : null, amount + (name.startsWith('動画') ? 0 : index * 10), name, index % 3 === 0 ? 'https://maps.example.test/?q=1' : null,
      JSON.stringify(isReceipt ? { kind: 'cash', label: null } : { kind: 'credit_card', label: '見本カード' }), JSON.stringify(isReceipt ? [{ name: 'パン', price: 240, quantity: 2, category: 'food' }, { name: '牛乳', price: 210, quantity: null, category: 'food' }] : []), category);
  }
  db.prepare("INSERT INTO spending_advice_reports (date_from, date_to, currency, provider_label, model, analytics_json, advice_markdown, record_count, generated_at) VALUES (?, ?, 'JPY', '手元の LLM', 'sample-model', '{}', ?, 40, ?)")
    .run(day(29), day(0), '## 気づいたこと\n- 食費がいちばん多く、**週末** に集まっています\n- 動画の見本は毎月の支払いのようです', at(5));
}

function throughput(db) {
  const add = db.prepare('INSERT INTO dev_throughput_daily (day, rv_merged, rv_by_repo, commits, collected_at, code_additions) VALUES (?, ?, ?, ?, ?, ?)');
  for (let index = 0; index < 28; index += 1) add.run(day(index), (index * 7) % 13, JSON.stringify({ 'LUDIARS/engine': (index * 7) % 9, 'LUDIARS/notes': 2 }), 10 + (index * 11) % 40, at(1), index % 9 === 8 ? null : 300 + (index * 733) % 5200);
}

export function seed(db) {
  for (const add of [events, browsing, usage, spending, throughput]) add(db);
}
/** 本物の GitHub・Revisor・手元の LLM へは聞きに行かない */
export const setup = async () => ({ env: { MEMORIA_GITHUB_API_BASE: 'http://127.0.0.1:9', REVISOR_URL: 'http://127.0.0.1:9' }, stop: async () => {} });


const SUBS = ['errors', 'schedule', 'github', 'claude', 'gemini', 'browsing', 'dig', 'activity', 'games', 'receipt', 'card', 'spending', 'throughput'];
export const pages = SUBS.map((name) => ({ name, path: `/ui/worklog/${name}`, clicks: ['.tab[data-tab="worklog"]', `.wl-subtab[data-sub="${name}"]`] }));
