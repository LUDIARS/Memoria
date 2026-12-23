// 見比べ用。Node 版が設定 (llm.concordia.module_path) から読み込む部品。Node 版の HTTP の実装を、偽の Concordia へ向けて返す
import { join } from 'node:path';
import { pathToFileURL } from 'node:url';

export async function createConcordiaSpawn() {
  const { ConcordiaSpawnClient } = await import(pathToFileURL(join(process.cwd(), 'concordia-spawn-client.ts')).href);
  return new ConcordiaSpawnClient({ url: process.env.MEMORIA_CONCORDIA_URL });
}
