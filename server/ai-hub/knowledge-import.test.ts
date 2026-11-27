import { test } from 'node:test';
import assert from 'node:assert/strict';
import { Hono } from 'hono';
import { openDb, getAiArticle } from '../db.js';
import { knowledgeArticleImport } from './knowledge-import.js';

test('only direct local adoption creates an article, and repeating it keeps the same ID', async () => {
  const db = openDb(':memory:');
  try {
    const app = new Hono();
    app.put('/api/ai/articles/imports/:key', knowledgeArticleImport(db));
    const url = 'http://localhost/api/ai/articles/imports/d3e725f7-4be2-4714-9a49-da271997b400';
    const article = { title: '採用記事', body_md: '採用した本文', source_url: 'https://example.org/report' };
    const put = (remoteAddress: string) => app.request(url, {
      method: 'PUT', headers: { 'content-type': 'application/json' }, body: JSON.stringify(article),
    }, { incoming: { socket: { remoteAddress } } });
    assert.equal((await put('192.0.2.1')).status, 403);
    const first = await put('127.0.0.1');
    assert.equal(first.status, 201);
    const { id } = await first.json() as { id: number };
    assert.equal(getAiArticle(db, id)?.body_md, article.body_md);
    const second = await put('127.0.0.1');
    assert.equal(second.status, 200);
    assert.deepEqual(await second.json(), { id });
  } finally {
    db.close();
  }
});
