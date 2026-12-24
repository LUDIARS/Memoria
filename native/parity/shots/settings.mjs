// 見比べる画像の材料: 設定、はじめての案内、ユーザーアプリ (通信の記録・ふるさと納税)。中身は全部、作り物
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

import { writeAdapters } from '../packet-samples.mjs';

const fakeTshark = join(dirname(fileURLToPath(import.meta.url)), '..', 'fixtures', 'bin', 'fake-tshark.sh');
const HERE = '192.0.2.10';

function captured() {
  const now = Math.floor(Date.now() / 1000);
  const known = [['api.anthropic.com', '203.0.113.20', 420], ['github.com', '203.0.113.21', 260], ['updates.example.test', '203.0.113.22', 180], ['cdn.example.test', '203.0.113.23', 90]];
  const names = [...known, ...Array.from({ length: 70 }, (_, i) => [`host-${i}.example.test`, `198.51.100.${i + 1}`, 60 - (i % 50)])];
  const line = (from, to, name, at) => [at, 'TLSv1.3', from, to, from === HERE ? '50000' : '443', from === HERE ? '443' : '50000', '', '', name, '', ''].join('\t');
  const lines = names.flatMap(([name, address, count]) => Array.from({ length: count }, (_, i) => line(HERE, address, name, now - i * 20)));
  const back = names.flatMap(([, address, count]) => Array.from({ length: Math.ceil(count / 3) }, (_, i) => line(address, HERE, '', now - i * 20)));
  return `${['frame.time_epoch', '...'].join('\t')}\n${[...lines, ...back].join('\n')}\n`;
}

export async function setup() {
  const logs = writeAdapters(mkdtempSync(join(tmpdir(), 'memoria-shots-')), [
    { dir: 'wifi', meta: { Friendly: 'Wi-Fi', Alias: 'Sample Wireless', Index: 3, LocalIps: [HERE, '2001:db8::10'] }, raw: captured() },
    { dir: 'ethernet', meta: { Friendly: 'イーサネット', Alias: 'Sample Ethernet', Index: 5, LocalIps: ['192.0.2.11'] }, raw: 'x\n' },
  ]);
  return { env: { MEMORIA_PACKETMON_LOG_ROOT: logs, MEMORIA_TSHARK_BIN: fakeTshark, MEMORIA_GITHUB_API_BASE: 'http://127.0.0.1:9', MEMORIA_LINE_API_BASE: 'http://127.0.0.1:9' }, stop: () => rmSync(logs, { recursive: true, force: true }) };
}

const RULES = [
  { id: 'shop', name: '出発したら買い物', enabled: true, event: 'depart', message: '', includeTasks: true, filter: { categories: ['買い物'], deadline: 'all' }, sendWhenEmpty: false, destinations: [{ kind: 'line' }] },
  { id: 'back', name: 'おかえり', enabled: false, event: 'arrive', message: 'おかえりなさい', includeTasks: false, filter: { categories: ['all'], deadline: 'due_today_or_overdue' }, sendWhenEmpty: true, destinations: [{ kind: 'discord', channel: 'announce' }] },
];

export function seed(db, dir) {
  const set = db.prepare('INSERT OR REPLACE INTO app_settings (key, value) VALUES (?, ?)');
  const settings = {
    'llm.openai.api_key': 'sample', 'llm.openai.model': 'sample-model', 'llm.summarize.provider': 'gemini', 'llm.summarize.model': 'gemini-2.5-pro', 'llm.dig.model': 'my-own-model', 'user.age': '30', 'user.sex': 'female', 'user.height_cm': '160', 'user.weight_kg': '52.5',
    'diary.global_memo': '自分の役割は、エンジンとツールの開発。\n推測で書くときは、そう断って書く。', 'features.home_presence.config': JSON.stringify({ enabled: true, nearRadiusM: 500 }), 'features.home_presence.rules': JSON.stringify(RULES),
    'features.external_share.voluptas_personality.enabled': '1', 'features.line.channel_access_token': 'sample', 'features.line.to': `U${'0'.repeat(32)}`, 'features.discord.enabled': '1', 'features.discord.bot_token': 'sample',
  };
  for (const [key, value] of Object.entries(settings)) set.run(key, value);
  db.exec("INSERT INTO work_locations (name, latitude, longitude, is_home) VALUES ('自宅', 35.68, 139.76, 1)");
  writeFileSync(join(dir, 'packet-monitor-registered.json'), JSON.stringify([{ key: 'updates.example.test', note: 'OS の更新', added_at: '2026-12-20T03:00:00Z' }]));
  for (const table of GIFT_TABLES) db.exec(table);
  const gift = db.prepare("INSERT INTO plugin_furusato_nozei_gifts (year, municipality, product_name, category, amount_yen, donated_at, expected_ship_start, expected_ship_end, arrived_at, source_url, created_at, updated_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 'x')");
  const year = new Date().getFullYear();
  gift.run(year, '見本市', '米 10kg', '米・穀物', 14_000, `${year}-02-03`, `${year}-03-01`, `${year}-03-31`, `${year}-03-12`, 'https://example.test/rice', '1');
  gift.run(year, '見本町', 'ホタテの貝柱 1kg', '魚介', 22_000, `${year}-11-20`, `${year}-12-10`, null, null, null, '2');
  gift.run(year, '見本村', '木のうつわ', null, 30_000, `${year}-12-01`, null, null, null, null, '3');
  const wish = db.prepare('INSERT INTO plugin_furusato_nozei_bookmarks (site, municipality, product_name, amount_yen, url, status, created_at) VALUES (?, ?, ?, ?, ?, ?, ?)');
  wish.run('見本サイト', '見本市', 'りんご 5kg', 12_000, 'https://example.test/apple', 'watching', '3'); wish.run('見本サイト', null, 'カニ', null, 'https://example.test/crab', 'watching', '2'); wish.run('見本サイト', '見本村', 'うどん', 8_000, 'https://example.test/udon', 'donated', '1');
  db.exec("INSERT INTO plugin_furusato_nozei_settings (id, annual_income_yen, updated_at) VALUES (1, 6000000, 'x')");
  db.prepare("INSERT INTO plugin_furusato_nozei_suggestions (year, body_md, created_at) VALUES (?, ?, '2026-12-20T03:00:00Z')").run(year, '## 残りの枠\n\nあと **1 万円** ほどです。\n\n- りんご 5kg\n- うどん');
  const trend = db.prepare("INSERT INTO plugin_trends (plugin_id, series, value, at) VALUES ('furusato-nozei', 'furusato_donation_yen', ?, ?)");
  trend.run(14_000, `${year}-02-03T00:00:00Z`); trend.run(22_000, `${year}-11-20T00:00:00Z`); trend.run(30_000, `${year}-12-01T00:00:00Z`);
}

/** ふるさと納税の表は、使ったときに作られる。種を入れるため、先に同じ形で作る (native/server/src/furusato/schema.cpp) */
export const GIFT_TABLES = [
  "CREATE TABLE IF NOT EXISTS plugin_furusato_nozei_settings (id INTEGER PRIMARY KEY CHECK (id = 1), annual_income_yen INTEGER NOT NULL DEFAULT 0, marital_status TEXT NOT NULL DEFAULT 'single', dependents_general INTEGER NOT NULL DEFAULT 0, dependents_specific INTEGER NOT NULL DEFAULT 0, social_insurance_rate REAL NOT NULL DEFAULT 0.15, other_deductions_yen INTEGER NOT NULL DEFAULT 0, updated_at TEXT NOT NULL)",
  'CREATE TABLE IF NOT EXISTS plugin_furusato_nozei_gifts (id INTEGER PRIMARY KEY AUTOINCREMENT, year INTEGER NOT NULL, municipality TEXT NOT NULL, product_name TEXT NOT NULL, category TEXT, amount_yen INTEGER NOT NULL, donated_at TEXT, expected_ship_start TEXT, expected_ship_end TEXT, arrived_at TEXT, notified_at TEXT, reminded_at TEXT, source_url TEXT, image_url TEXT, memo TEXT, created_at TEXT NOT NULL, updated_at TEXT NOT NULL)',
  "CREATE TABLE IF NOT EXISTS plugin_furusato_nozei_bookmarks (id INTEGER PRIMARY KEY AUTOINCREMENT, site TEXT, municipality TEXT, product_name TEXT NOT NULL, amount_yen INTEGER, url TEXT NOT NULL, image_url TEXT, category TEXT, memo TEXT, status TEXT NOT NULL DEFAULT 'watching', created_at TEXT NOT NULL, converted_gift_id INTEGER)",
  'CREATE TABLE IF NOT EXISTS plugin_furusato_nozei_suggestions (id INTEGER PRIMARY KEY AUTOINCREMENT, year INTEGER NOT NULL, body_md TEXT NOT NULL, created_at TEXT NOT NULL)',
];

const settings = (tab) => ['#aiSettingsBtn', `.settings-tab[data-stab="${tab}"]`];
const PACKETS = '/ui/userapps/packets';
const GIFTS = '/ui/userapps/furusato';
export const pages = [
  { name: 'ai', path: '/ui/settings/ai', clicks: settings('ai') }, { name: 'api', path: '/ui/settings/api', clicks: settings('api') }, { name: 'profile', path: '/ui/settings/profile', clicks: settings('profile') }, { name: 'privacy', path: '/ui/settings/privacy', clicks: settings('privacy') },
  { name: 'discord', path: '/ui/settings/discord', clicks: settings('discord') }, { name: 'home', path: '/ui/settings/home', clicks: settings('home-presence') }, { name: 'setup', path: '/ui/settings/setup', clicks: settings('setup') },
  ...[1, 2, 3, 4, 5, 6].map((step) => ({ name: `tutorial-${step}`, path: `/ui/tutorial?step=${step}`, clicks: [...settings('setup'), '#tutorialReopenBtn', `.tutorial-step[data-step="${step}"]`] })),
  { name: 'packets', path: PACKETS }, { name: 'packet', path: `${PACKETS}?open=api.anthropic.com` }, { name: 'processes', path: `${PACKETS}?view=apps` },
  ...['gifts', 'wishes', 'advice', 'income'].map((view) => ({ name: `furusato-${view}`, path: `${GIFTS}?view=${view}`, clicks: ['.tab[data-tab="userapps"]', '.userapps-item'] })),
];
