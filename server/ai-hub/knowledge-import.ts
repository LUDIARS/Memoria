import type Database from 'better-sqlite3';
import type { Context } from 'hono';
import { insertAiArticle } from '../db.js';
import { isDirectLoopbackRequest } from '../lib/local-request.js';

interface KnowledgeArticle {
  title: string;
  body_md: string;
  source_url: string;
}

function validArticle(input: unknown): input is KnowledgeArticle {
  if (!input || typeof input !== 'object') return false;
  const article = input as Partial<KnowledgeArticle>;
  if (typeof article.title !== 'string' || !article.title.trim() ||
      typeof article.body_md !== 'string' || !article.body_md.trim() ||
      typeof article.source_url !== 'string' || !URL.canParse(article.source_url)) return false;
  return ['https:', 'http:'].includes(new URL(article.source_url).protocol);
}

export function knowledgeArticleImport(db: Database.Database) {
  return async (c: Context) => {
    if (!isDirectLoopbackRequest(c)) return c.json({ error: 'local_only' }, 403);
    const key = c.req.param('key');
    if (!key || !/^[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}$/.test(key))
      return c.json({ error: 'invalid_publication_key' }, 400);
    const input: unknown = await c.req.json().catch(() => null);
    if (!validArticle(input)) return c.json({ error: 'invalid_article' }, 400);

    const topic = 'concordia:knowledge:' + key;
    const result = db.transaction(() => {
      const previous = db.prepare('SELECT id FROM ai_articles WHERE topic_key=?').get(topic) as { id: number } | undefined;
      if (previous) return { id: previous.id, created: false };
      const id = insertAiArticle(db, {
        title: input.title, body_md: input.body_md, topic_key: topic, origin: 'requested',
        source_refs: [{ kind: 'knowledge_article', ref: input.source_url }],
        tags: [{ category: '内容タイプ', value: 'ナレッジ' }],
      });
      return { id, created: true };
    }).immediate();
    return c.json({ id: result.id }, result.created ? 201 : 200);
  };
}
