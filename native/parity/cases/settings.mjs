// 設定と小さな記録: 手引き・プライバシー・拡張の規則・実装メモ・通知の購読・在席・鮮度・ロードマップ
import { fileURLToPath } from 'node:url';

export const env = { LUDIARS_ROOT: fileURLToPath(new URL('../fixtures', import.meta.url)) };

export function seed(db) {
  db.exec(`
    INSERT INTO app_settings (key, value) VALUES ('features.meals.enabled', 'OFF'), ('features.tracks.visible', ''),
      ('features.workplace.match.radius_m', 'abc'), ('features.tasks.reminder.hour', ' 7 '), ('github_token', 'dummy');
    INSERT INTO weather_snapshots (fetched_at, date, lat, lon) VALUES (1700000000000, '2023-11-15', 35.5, 139.5);
  `);
}

// Alexa と Legatus の古い経路は C++ 版に入れない (K.M. 2026-12-24)
const DROPPED_DOCS = new Set(['alexa', 'legatus']);
const withoutDroppedDocs = (body) => ({ docs: body.docs.filter((doc) => !DROPPED_DOCS.has(doc.key)) });
const withoutLegatus = (body) => { delete body.settings.legatus_enabled; return body; };

const note = (body) => ({ method: 'POST', path: '/api/implementation-notes', body });
const checkIn = (body, headers) => ({ method: 'POST', path: '/api/attendance/ingest', body, headers });
const ingestKey = 'test-ingest-key-1234';

export const requests = [
  { path: '/api/setup-docs', intended: withoutDroppedDocs },
  ...['tailscale', 'cloudflare', 'sharing', 'mcp', 'packetmon', 'nothing'].map((key) => ({ path: `/api/setup-docs/${key}` })),

  { path: '/api/privacy/settings', intended: withoutLegatus },
  { method: 'PATCH', path: '/api/privacy/settings', intended: withoutLegatus, body: {
    meals_enabled: true, tracks_enabled: false, mcp_autostart_enabled: 'yes', actio_share_url: '  http://actio.test  ',
    tasks_reminder_hour: 25.7, tasks_reminder_minute: -3, workplace_match_radius_m: 100.9, workplace_max_speed_kmh: 3.5, weather_enabled: false, unknown: 1,
  } },
  { method: 'PATCH', path: '/api/privacy/settings', intended: withoutLegatus, body: {} },
  { method: 'PATCH', path: '/api/privacy/settings', intended: withoutLegatus, body: 'not json' },

  { path: '/api/maps/config' },
  { method: 'PATCH', path: '/api/maps/config', body: { apiKey: ' key ' } },
  { method: 'PATCH', path: '/api/maps/config', body: { apiKey: 1 } },
  { path: '/api/maps/config' },

  { path: '/api/tutorial/status' },
  { method: 'POST', path: '/api/tutorial/complete' },
  { path: '/api/tutorial/status' },
  { method: 'POST', path: '/api/tutorial/reset' },
  { path: '/api/tutorial/status' },

  { path: '/api/extension/rules' },
  { method: 'PUT', path: '/api/extension/rules', body: {
    chat_domains: [{ host: 'a.test', source: 'claude', enabled: false, more: [1] }, { host: 'b.test', source: 'other' }, null, 3],
    impl_rules: [{ host_pattern: 'github.com', keywords: [] }, { host_pattern: 'x' }], notion_domains: 'no',
  } },
  { path: '/api/extension/rules' },

  note({ title: '  一つ目 ', product: 'Memoria', good_points: ['a', null, 2], shareable: 'yes' }),
  note({ title: 12.5, attachment_type: 'url', attachment_value: ' https://example.com ', shareable: 0 }),
  note({ title: '   ' }),
  note('[]'),
  { path: '/api/implementation-notes' },
  { path: '/api/implementation-notes?shareable=1&limit=5' },
  { path: '/api/implementation-notes?shareable=0&offset=-4' },
  { path: '/api/implementation-notes?limit=1&offset=1' },
  { path: '/api/implementation-notes?limit=abc' },
  { method: 'PATCH', path: '/api/implementation-notes/1', body: { title: ' 直した ', shareable: false, good_points: 5 } },
  { method: 'PATCH', path: '/api/implementation-notes/1', body: {} },
  { method: 'PATCH', path: '/api/implementation-notes/9', body: { title: 'x' } },
  { method: 'PATCH', path: '/api/implementation-notes/x', body: { title: 'x' } },
  { method: 'DELETE', path: '/api/implementation-notes/2' },
  { method: 'DELETE', path: '/api/implementation-notes/2' },

  { method: 'POST', path: '/api/push/subscribe', headers: { 'user-agent': 'parity' }, body: { endpoint: 'https://push.test/1', keys: { p256dh: 'p', auth: 'a' }, label: '机' } },
  { method: 'POST', path: '/api/push/subscribe', body: { endpoint: 'https://push.test/1', keys: { p256dh: 'p2', auth: 'a2' } } },
  { method: 'POST', path: '/api/push/subscribe', body: { endpoint: 'https://push.test/2', keys: { p256dh: 'p' } } },
  { method: 'POST', path: '/api/push/subscribe', body: { endpoint: '', keys: { p256dh: 'p', auth: 'a' } }, note: '空の届け先' },
  { path: '/api/push/subscriptions' },
  { method: 'DELETE', path: '/api/push/subscriptions/x' },
  { method: 'DELETE', path: '/api/push/subscriptions/1' },
  { method: 'DELETE', path: '/api/push/subscriptions/1' },

  checkIn({ userId: ' u1 ', facilityId: 'f1', checkedInAt: 1700000000000, reservationId: '  ', source: 'x'.repeat(60), name: '残さない' }),
  checkIn({ type: 'attendance.checked_in', userId: 'u2', facilityId: 'f2', checkedInAt: '1700000000001', reservationId: 'r' }),
  checkIn({ type: 'attendance.left', userId: 'u', facilityId: 'f', checkedInAt: 1 }),
  checkIn({ facilityId: 'f', checkedInAt: 1 }),
  checkIn({ userId: 'u', checkedInAt: 1 }),
  checkIn({ userId: 'u', facilityId: 'f' }),
  checkIn('null'),
  { path: '/api/attendance/recent' },
  { path: '/api/attendance/recent?facility=f1&limit=0' },
  { path: '/api/attendance/recent?limit=1' },

  { path: '/api/locations/settings' },
  { method: 'DELETE', path: '/api/locations/settings/key' },
  { path: '/api/locations/settings' },

  { path: '/api/staleness', mask: ['served_at'] },
  { path: '/api/server/info', mask: ['port', 'extension_url', 'data_dir'] },
  { path: '/api/roadmaps?month=2026-01' },
  { path: '/api/roadmaps' },
  { path: '/api/roadmaps?month=2026-1' },
  { path: '/api/public-goals' },
];

// 鍵を決めたあとの受け口。鍵の値は作るたびに変わるので、DB に直接入れておく組で比べる
export const variants = [{
  name: 'ingest-key',
  seed: (db) => db.prepare("INSERT INTO app_settings (key, value) VALUES ('locations.ingest_key', ?)").run(ingestKey),
  requests: [
    { path: '/api/locations/settings' },
    checkIn({ userId: 'u', facilityId: 'f', checkedInAt: 5 }),
    checkIn({ userId: 'u', facilityId: 'f', checkedInAt: 5 }, { 'x-memoria-ingest-key': 'wrong' }),
    checkIn({ userId: 'u', facilityId: 'f', checkedInAt: 5 }, { 'x-memoria-ingest-key': ingestKey }),
    checkIn({ userId: 'u', facilityId: 'f', checkedInAt: 6 }, { authorization: `Bearer  ${ingestKey} ` }),
    checkIn({ userId: 'u', facilityId: 'f', checkedInAt: 7 }, { authorization: `Basic ${Buffer.from(`own:${ingestKey}`).toString('base64')}` }),
    checkIn({ userId: 'u', facilityId: 'f', checkedInAt: 8 }, { authorization: `Basic ${Buffer.from('own:wrong').toString('base64')}` }),
  ],
}];
