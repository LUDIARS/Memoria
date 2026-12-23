#!/usr/bin/env node
// 見比べ用の偽の claude。渡された引数と依頼文をそのまま返事に入れるので、結果の行を比べれば、道具やモデルの指定も比べられる
import { text } from 'node:stream/consumers';

const seen = JSON.stringify({ args: process.argv.slice(2), prompt: await text(process.stdin) });
const reply = JSON.stringify({ summary: seen, description: seen, sources: [], words: [], results: [{ url: 'https://echo.test/', title: seen }], related: true, score: 0.5, reason: seen });
// Node 版は、長い出力の受け取りの切れ目で日本語が化けることがあるので、英数字だけにして返す
process.stdout.write(reply.replace(/[^\x20-\x7e]/g, (unit) => `\\u${unit.charCodeAt(0).toString(16).padStart(4, '0')}`));
