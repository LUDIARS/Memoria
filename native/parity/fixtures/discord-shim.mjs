// Node 版の discord.js が使う REST の宛先を、偽の Discord へ向ける。Gateway の宛先は、REST の返事 (/gateway/bot) で決まる
import { createRequire } from 'node:module';
import { join } from 'node:path';

const base = process.env.MEMORIA_DISCORD_API_BASE;
if (base) {
  const discord = createRequire(join(process.cwd(), 'index.js')).resolve('discord.js');
  createRequire(discord)('@discordjs/rest').DefaultRestOptions.api = base;
}
