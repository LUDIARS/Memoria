// 見比べる画像の材料: 日記・傾向・今月の目標。中身は全部、作り物。目標のロードマップは LUDIARS_ROOT が要るので、無ければ「読めません」になる
const DAY_MS = 86_400_000;
const dayText = (back) => new Date(Date.now() - back * DAY_MS).toLocaleDateString('sv-SE', { timeZone: 'Asia/Tokyo' });
const TODAY = dayText(0);
const SHOWN = dayText(1);
const at = (day, time) => new Date(`${day}T${time}+09:00`).toISOString();
const SITES = [['docs.example.test', '文書サイト', 'docs', '仕様と手引きを置く所'], ['video.example.test', '動画サイト', 'video', '講演や解説の動画'], ['news.example.test', 'ニュース', 'news', '技術の記事のまとめ'], ['shop.example.test', '', '', ''], ['forum.example.test', '掲示板', 'community', '質問と答え']];

function seedDiaries(db) {
  const entry = db.prepare('INSERT INTO diary_entries (date, work_content, highlights, work_minutes, notes, status, error) VALUES (?, ?, ?, ?, ?, ?, ?)');
  for (let back = 1; back < 60; back += 1) {
    if (back % 9 === 5) continue;
    entry.run(dayText(back), '09:00〜11:30 描画の土台を直した。メモリの割り当てを 1 か所にまとめ、テストを足した。\n13:00〜16:00 日記の画面を作った。\n20:00〜21:00 記事を読んだ。', '・描画の土台がまとまった\n・画面の見た目が決まった\n・明日は端末で確かめる', 180 + (back * 53) % 300, back === 1 ? '午後は外で作業した。' : null, back === 6 ? 'error' : 'done', back === 6 ? 'claude exited with 1' : null);
  }
  const monday = (back) => { const day = new Date(`${dayText(back)}T00:00:00Z`); day.setUTCDate(day.getUTCDate() - (day.getUTCDay() + 6) % 7); return day.toISOString().slice(0, 10); };
  db.prepare("INSERT INTO weekly_reports (week_start, week_end, month, week_in_month, summary, github_summary_json, status) VALUES (?, ?, ?, 1, ?, ?, 'done')")
    .run(monday(7), dayText(1), monday(7).slice(0, 7), '描画の土台と、日記の画面を中心に進めた週。', JSON.stringify({ repos: [{ repo: 'example/engine', count: 24 }, { repo: 'example/tools', count: 7 }], total: 31 }));
  db.prepare('INSERT INTO diary_sections (date, source, title, markdown) VALUES (?, ?, ?, ?)').run(SHOWN, 'concordia', '今日のゴール', '- [x] 画面を決める\n- 端末で確かめる\n\n| 項目 | 結果 |\n|---|---|\n| 試験 | 済み |');
  db.prepare("INSERT INTO weather_snapshots (fetched_at, date, lat, lon, current_json, hourly_json, daily_json) VALUES (1, ?, 35, 139, NULL, NULL, ?)").run(SHOWN, JSON.stringify({ time: [SHOWN], weather_code: [61], temperature_max: [12.5], temperature_min: [4.1], precipitation_sum: [3.2], sunrise: [], sunset: [] }));
}

function seedDay(db, day) {
  const visit = db.prepare("INSERT INTO visit_events (url, domain, title, visited_at, source) VALUES (?, ?, 'x', ?, 'browser')");
  for (let index = 0; index < 240; index += 1) {
    const [domain] = SITES[index % 7 % SITES.length];
    visit.run(`https://${domain}/${index}`, domain, at(day, `${String(8 + index * 7 % 15).padStart(2, '0')}:${String(index % 60).padStart(2, '0')}:00`));
  }
  const event = db.prepare('INSERT INTO activity_events (kind, occurred_at, source, ref_id, content) VALUES (?, ?, ?, ?, ?)');
  for (let index = 0; index < 14; index += 1) event.run(index % 3 ? 'claude_code_prompt' : 'git_commit', at(day, `${String(9 + index % 10).padStart(2, '0')}:20:00`), 'engine', `0123456789ab${index}`, index % 3 ? '日記の画面の並びを直して、試験も足してください' : 'メモリの割り当てを 1 か所にまとめる');
  const meal = db.prepare("INSERT INTO meals (photo_path, eaten_at, description, calories, additions_json, nutrients_json, ai_status) VALUES ('x.jpg', ?, ?, ?, ?, ?, 'done')");
  meal.run(at(day, '12:15:00'), 'カレーライス', 812, JSON.stringify([{ name: 'らっきょう', calories: 20 }]), JSON.stringify({ protein_g: 20, fat_g: 22, carbs_g: 110, fiber_g: 6, sodium_mg: 1800 }));
  meal.run(at(day, '19:30:00'), '焼き魚の定食', 640, null, JSON.stringify({ protein_g: 35, fat_g: 18, carbs_g: 80, fiber_g: 5, sodium_mg: 1500 }));
  const dig = db.prepare("INSERT INTO dig_sessions (query, status, created_at, result_json) VALUES (?, 'done', ?, ?)");
  dig.run('Vulkan のメモリ割り当ての定石', at(day, '15:00:00').slice(0, 19).replace('T', ' '), JSON.stringify({ summary: '大きく取って分けるのが基本。用途ごとに分ける。', sources: [{ url: 'https://s.test/', title: 's' }] }));
}

function seedWalks(db) {
  const north = (meters) => 35 + meters / 111_195;
  const place = db.prepare('INSERT INTO work_locations (name, latitude, longitude, radius_m, is_home) VALUES (?, ?, 139, 150, ?)');
  place.run('自宅', north(0), 1);
  place.run('喫茶店', north(3000), 0);
  place.run('図書館', north(6000), 0);
  const fix = db.prepare("INSERT INTO gps_locations (user_id, device_id, recorded_at, lat, lon, accuracy_m, samples_count, place_resolved_at) VALUES ('me', 'phone', ?, ?, 139, 5, 1, 1)");
  for (let back = 1; back < 8; back += 1) {
    let time = Date.parse(at(dayText(back), '09:00:00'));
    const go = (meters, minutes) => { time += minutes * 60_000; fix.run(new Date(time).toISOString(), north(meters)); };
    for (let step = 0; step < 6; step += 1) go(0, 10);
    for (let step = 1; step <= 10; step += 1) go(step * 70, 1);
    for (let step = 0; step < 12 + back; step += 1) go(back % 2 ? 3000 : 6000, 10);
    for (let step = 0; step < 3; step += 1) go(20_000, 10);
  }
}

export function seed(db) {
  try { db.exec('ALTER TABLE app_samples ADD COLUMN input_active INTEGER'); } catch { /* もうある */ }		// Node 版の集計が要る列
  seedDiaries(db);
  seedDay(db, SHOWN);
  seedWalks(db);
  const site = db.prepare("INSERT INTO domain_catalog (domain, title, site_name, description, kind, status) VALUES (?, '', ?, ?, ?, 'done')");
  for (const [domain, name, kind, description] of SITES) site.run(domain, name, description, kind);
  const bookmark = db.prepare("INSERT INTO bookmarks (id, url, title, html_path, summary, status, created_at, updated_at) VALUES (?, ?, ?, 'x.html', '要点をまとめた解説。', 'done', ?, ?)");
  const category = db.prepare('INSERT INTO bookmark_categories (bookmark_id, category) VALUES (?, ?)');
  const access = db.prepare('INSERT INTO accesses (bookmark_id, accessed_at) VALUES (?, ?)');
  for (let id = 1; id <= 60; id += 1) {
    const time = at(dayText(1 + id % 20), '14:00:00').slice(0, 19).replace('T', ' ');
    bookmark.run(id, `https://${SITES[id % 5][0]}/b/${id}`, ['Vulkan のメモリを読み解く', 'C++23 の新しい書き方', 'SQLite の全文検索', 'WebGPU のシェーダ入門'][id % 4], time, time);
    category.run(id, ['graphics', 'C++', 'データベース', 'ゲーム開発'][id % 4]);
    for (let index = 0; index < id % 4; index += 1) access.run(id, at(dayText(1 + (id + index) % 7), '16:00:00').slice(0, 19).replace('T', ' '));
  }
  for (const [key, value] of Object.entries({ 'user.age': '30', 'user.sex': 'male', 'user.weight_kg': '62', 'user.height_cm': '171', 'user.activity_level': 'light' })) db.prepare('INSERT INTO app_settings (key, value) VALUES (?, ?)').run(key, value);
}

const tab = (name) => `.tab[data-tab="${name}"]`;
export const pages = [
  { name: 'diary-day', path: `/ui/diary?date=${SHOWN}`, clicks: [tab('diary'), ...SHOWN.slice(0, 7) === TODAY.slice(0, 7) ? [] : ['#diaryPrevMonth'], `.diary-cell[data-date="${SHOWN}"]`] },
  { name: 'trends', path: '/ui/trends', clicks: [tab('trends')] },
  { name: 'goals', path: '/ui/goals', clicks: [tab('goals')] },
];
