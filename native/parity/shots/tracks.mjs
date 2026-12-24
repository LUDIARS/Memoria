// 見比べる画像の材料: ログ > 軌跡。地図の鍵は入れない (本物の Google へつながないため)。位置は作り物
const PLACES = [['見本の家', 35.7, 139.7], ['見本の会社', 35.68, 139.76]];

export function seed(db) {
  const place = db.prepare("INSERT INTO work_locations (name, latitude, longitude, is_home, created_at) VALUES (?, ?, ?, ?, '2026-01-01 00:00:00')");
  PLACES.forEach(([name, lat, lon], index) => place.run(index === 0 ? '自宅' : name, lat, lon, index === 0 ? 1 : 0));
  const fix = db.prepare("INSERT INTO gps_locations (user_id, device_id, recorded_at, lat, lon, accuracy_m, velocity_kmh, place_name, place_address, place_source) VALUES ('me', 'phone', ?, ?, ?, ?, ?, ?, ?, 'places')");
  const now = Date.now();
  for (let day = 11; day >= 2; day -= 1) fix.run(new Date(now - day * 86_400_000).toISOString(), 35.7, 139.7, 10, 0, '見本の家', null);
  for (let index = 159; index >= 0; index -= 1) {
    const [name, lat, lon] = PLACES[index < 60 ? 1 : 0];
    const isOnTheWay = index >= 60 && index < 75;
    const share = (index - 60) / 15;
    fix.run(new Date(now - index * 5 * 60_000).toISOString(), isOnTheWay ? 35.68 + 0.02 * share : lat, isOnTheWay ? 139.76 - 0.06 * share : lon, 8 + index % 9, isOnTheWay ? 32 : 0, index === 0 ? null : isOnTheWay ? null : name, index === 0 ? null : '東京都千代田区見本町 1-2-3');
  }
}

export const pages = [
  { name: 'tracks', path: '/ui/worklog/tracks', clicks: ['.tab[data-tab="worklog"]', '.wl-subtab[data-sub="tracks"]'] },
  { name: 'guide', path: '/ui/worklog/tracks/guide', clicks: ['.tab[data-tab="worklog"]', '.wl-subtab[data-sub="tracks"]', '#tracksHowtoBtn'] },
];
