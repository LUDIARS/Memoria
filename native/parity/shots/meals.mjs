// 見比べる画像の材料: 食事。写真は、色だけの作り物
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { crc32, deflateSync } from 'node:zlib';

import { NO_CLAUDE, saveSettings } from '../lib/fake-llm-api.mjs';

const SIDE = 64;

/** 下に向かって明るくなる、1 色の PNG */
function plate([red, green, blue]) {
  const lines = Buffer.concat(Array.from({ length: SIDE }, (_, y) => Buffer.from([0, ...Array.from({ length: SIDE }, () => [red, green, blue].map((color) => Math.min(255, color + y))).flat()])));
  const chunk = (type, data) => {
    const body = Buffer.concat([Buffer.from(type), data]);
    const size = Buffer.alloc(4);
    size.writeUInt32BE(data.length);
    const sum = Buffer.alloc(4);
    sum.writeUInt32BE(crc32(body));
    return Buffer.concat([size, body, sum]);
  };
  const head = Buffer.alloc(13);
  head.writeUInt32BE(SIDE, 0);
  head.writeUInt32BE(SIDE, 4);
  head.set([8, 2], 8);
  return Buffer.concat([Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]), chunk('IHDR', head), chunk('IDAT', deflateSync(lines)), chunk('IEND', Buffer.alloc(0))]);
}

const DISHES = [
  ['カレーライスとサラダ', 820, [150, 90, 20]], ['ざるそば', 410, [90, 90, 80]], ['焼き魚定食 (さば・ごはん・味噌汁・小鉢)', 690, [80, 110, 140]], ['トーストとヨーグルト', 380, [180, 150, 90]], ['ラーメン', 760, [170, 60, 40]], ['おにぎり 2 つ', 360, null],
];

export function seed(db, dir) {
  saveSettings(db, NO_CLAUDE);		// 起動時の積み直しで、本物の CLI を起こさない
  mkdirSync(join(dir, 'meals'), { recursive: true });
  const add = db.prepare('INSERT INTO meals (id, photo_path, eaten_at, lat, lon, location_label, location_source, description, calories, ai_status, ai_error, user_note, additions_json) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)');
  for (let index = 0; index < 9; index += 1) {
    const [name, calories, color] = DISHES[index % DISHES.length];
    const id = 20 - index;
    if (color) writeFileSync(join(dir, 'meals', `${id}.png`), plate(color));
    const state = index === 5 ? 'pending' : index === 6 ? 'error' : 'done';
    add.run(id, color ? `${id}.png` : '', `2026-12-${String(20 - Math.floor(index / 3)).padStart(2, '0')}T${['10', '03', '22'][index % 3]}:15:00.000Z`, index % 4 === 3 ? null : 35.68 + index / 100, index % 4 === 3 ? null : 139.76, index % 4 === 3 ? null : ['手動入力', 'GPS 軌跡 ±5分 (12:14)', '写真メタデータ (EXIF)'][index % 3], index % 4 === 3 ? 'none' : 'manual',
      state === 'done' ? name : null, state === 'done' ? calories : null, state, state === 'error' ? 'vision output is not JSON' : null, index === 0 ? '大盛り。福神漬けは残した' : null,
      index === 0 ? JSON.stringify([{ name: 'バニラアイス', calories: 180, added_at: '2026-12-20T11:00:00.000Z' }, { name: 'コーヒー', calories: null, added_at: '2026-12-20T11:10:00.000Z' }]) : null);
  }
}

export const pages = [
  { name: 'meals', path: '/ui/meals', clicks: ['.tab[data-tab="meals"]'] },
  { name: 'edit', path: '/ui/meals/20/edit', clicks: ['.tab[data-tab="meals"]', '.meal-edit-full-btn[data-id="20"]'] },
  { name: 'manual', path: '/ui/meals/new/manual', clicks: ['.tab[data-tab="meals"]', '#mealsManualBtn'] },
];
