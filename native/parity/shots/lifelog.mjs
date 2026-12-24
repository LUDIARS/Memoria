// 見比べる画像の材料: データベース > 作業場所・アプリ・既知エンドポイント・天気・プロジェクト、交通、タスク。中身は全部、作り物
import { writeFileSync } from 'node:fs';
import { join } from 'node:path';

import { actioTask, startActio } from '../lib/fake-actio.mjs';

const day = (offset) => new Date(Date.now() + offset * 86_400_000).toISOString().slice(0, 10);
const old = (n, more) => actioTask(`old-${n}`, { pluginId: 'memoria', pluginRef: `memoria:${n}`, ...more });
const TASKS = [
  old(1, { title: 'メモリ割り当ての図を直す', description: '図 3 の矢印が逆。\n凡例も足す。', category: '開発, 図', deadline: day(-1) }), old(2, { title: '読書会の準備', category: '学習', deadline: `${day(0)}T19:00`, status: 'in_progress' }),
  old(3, { title: 'シェーダのまとめを書く', category: '学習', creatorType: 'ai' }), old(4, { title: '切符を取る', deadline: `${day(6)}T10:00`, category: '旅行' }), old(5, { title: '小さなエンジンを 1 つ仕上げる', kind: 'goal', category: '開発' }),
  ...Array.from({ length: 5 }, (_, i) => old(10 + i, { title: `見本のタスク ${i + 1}`, deadline: day(3 + i), category: i % 2 ? '開発' : null })), old(20, { title: '済んだもの', status: 'done' }),
];

/** タスクは Actio の代わりから読む。前の画面の本体と、新しい画面の本体が同じものを見る */
export async function setup() {
  const actio = await startActio({ tasks: TASKS });
  // 本物の GitHub へは聞きに行かない (直近のコミットは、つながらないときの見た目になる)
  return { env: { ACTIO_URL: actio.base, MEMORIA_GITHUB_API_BASE: 'http://127.0.0.1:9' }, stop: actio.stop };
}

const HOUR_MS = 3_600_000;
function weatherRow(db) {
  const now = Date.now();
  const local = (ms) => new Date(ms + 9 * HOUR_MS).toISOString();
  const today = local(now).slice(0, 10);
  const hours = Array.from({ length: 24 }, (_, i) => `${today}T${String(i).padStart(2, '0')}:00`);
  const rain = hours.map((_, i) => (i > 16 ? 1.2 : 0));
  const hourly = { time: hours, temperature: hours.map((_, i) => 8 + Math.sin(i / 4) * 5), precipitation: rain, precipitation_probability: rain.map((mm) => (mm > 0 ? 70 : 10)), weather_code: rain.map((mm) => (mm > 0 ? 61 : 2)) };
  db.prepare('INSERT INTO weather_snapshots (fetched_at, date, lat, lon, current_json, hourly_json, daily_json) VALUES (?, ?, 35.681, 139.767, ?, ?, ?)')
    .run(now, today, JSON.stringify({ time: `${local(now).slice(0, 16)}`, weather_code: 2, temperature: 11, precipitation: 0 }), JSON.stringify(hourly), JSON.stringify({ time: [today], weather_code: [61], temperature_max: [14.2], temperature_min: [3.1], precipitation_sum: [8.4] }));
}

export function seed(db, dir) {
  const place = db.prepare('INSERT INTO work_locations (name, address, latitude, longitude, description, url, tags, wifi_ssids, is_home) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)');
  place.run('自宅', '東京都見本区 1-2-3', 35.68, 139.76, null, null, null, 'Sample-WiFi', 1);
  place.run('見本の図書館', '東京都見本区 4-5', 35.69, 139.75, '2 階の窓側に電源あり。\n月曜は休み。', 'https://example.test/library', '静か, 電源, 無料', null, 0);
  place.run('駅前の喫茶店', null, null, null, 'コーヒーがおいしい', null, 'wifi', null, 0);
  const app = db.prepare("INSERT INTO applications (process_name, name, kind, description, status, classified_at) VALUES (?, ?, ?, ?, ?, '2026-12-20 03:00:00')");
  for (const [process, name, kind, description] of [['Code', 'Visual Studio Code', 'work', 'コードを書くエディタ。'], ['chrome', 'Google Chrome', 'browser', 'ウェブを見るためのブラウザ。'], ['blender', 'Blender', 'creative', '3D の形と動きを作る道具。'], ['Discord', 'Discord', 'messaging', '話すための道具。']]) app.run(process, name, kind, description, 'done');
  app.run('unknown-tool', null, null, null, 'pending');
  const repo = db.prepare(`INSERT INTO repo_watch (id, provider, owner, name, html_url, sort_order, default_branch, open_pr_count, open_issue_count, last_commit_message, last_commit_at, ci_status, ci_conclusion, ci_workflow_name, fetched_at)
    VALUES (?, 'github', 'sample', ?, ?, ?, 'main', ?, ?, ?, ?, 'completed', ?, 'CI', ?)`);
  ['engine', 'renderer', 'tools'].forEach((name, i) => repo.run(i + 1, name, `https://github.com/sample/${name}`, i, 3 - i, i, `${name} の割り当てを直す`, `${day(-i)}T01:00:00Z`, i === 1 ? 'failure' : 'success', `${day(0)} 00:00:00`));
  const item = db.prepare("INSERT INTO repo_watch_items (repo_id, kind, number, title, html_url, state, author, updated_at) VALUES (1, ?, ?, ?, 'https://github.com/sample/engine', 'open', 'sample', ?)");
  for (let i = 1; i < 6; i += 1) item.run(i % 2 ? 'pr' : 'issue', i, `見本の変更 ${i}`, `${day(-i)}T01:00:00Z`);
  const ride = db.prepare('INSERT INTO transit_rides (from_station, to_station, line_name, train_type, departure_at, arrival_at, duration_min, fare_yen, notes, detected_from_gps, max_speed_kmh) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)');
  ride.run('東京', '品川', 'JR 山手線', '各停', `${day(-1)}T08:00`, `${day(-1)}T08:11`, 11, 180, null, 0, null);
  ride.run('品川', '渋谷', null, null, `${day(-1)}T19:00`, `${day(-1)}T19:12`, 12, null, '雨で遅れた', 1, 78);
  writeFileSync(join(dir, 'packet-monitor-registered.json'), JSON.stringify([{ key: 'updates.example.test', note: 'OS の更新', added_at: '2026-12-20T03:00:00Z' }]));
  db.exec("INSERT INTO app_settings (key, value) VALUES ('features.weather.rain_alert.enabled', '0')");
  weatherRow(db);
}

const database = (sub) => ['.tab[data-tab="database"]', `[data-db-sub="${sub}"]`];
export const pages = [
  { name: 'workplace', path: '/ui/database/workplace', clicks: database('workplace') }, { name: 'workplace-edit', path: '/ui/database/workplace?open=2', clicks: [...database('workplace'), '[data-workplace-open="2"]'] },
  { name: 'apps', path: '/ui/database/apps', clicks: database('apps') }, { name: 'apps-edit', path: '/ui/database/apps?open=Code', clicks: [...database('apps'), '[data-app="Code"]'] }, { name: 'endpoints', path: '/ui/database/endpoints', clicks: database('endpoints') },
  { name: 'weather', path: '/ui/database/weather', clicks: database('weather') }, { name: 'projects', path: '/ui/database/projects', clicks: database('projects') }, { name: 'project', path: '/ui/database/projects?open=1', clicks: [...database('projects'), '.repo-toggle-btn'] },
  { name: 'search', path: '/ui/transit/search', clicks: ['.tab[data-tab="transit"]'] }, { name: 'rides', path: '/ui/transit/rides', clicks: ['.tab[data-tab="transit"]', '[data-transit-sub="rides"]'] },
  { name: 'tasks', path: '/ui/tasks', clicks: ['.tab[data-tab="tasks"]'] }, { name: 'task-edit', path: '/ui/tasks/board?open=2', clicks: ['.tab[data-tab="tasks"]', '[data-task-open="2"]'] },
];
