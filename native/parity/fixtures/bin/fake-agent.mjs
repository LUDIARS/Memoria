#!/usr/bin/env node
// 見比べ用の、作業を任される CLI (claude・codex・gemini の代わり)。引数・依頼文・見えている環境変数をそのまま出す。
// 依頼文の AGENT{…} のとおりに振る舞う: { "sleepMs", "exit", "kill", "lines" (終わりに出す行), "silent" }
import { setTimeout as wait } from 'node:timers/promises';
import { text } from 'node:stream/consumers';

const prompt = await text(process.stdin);
const order = JSON.parse(/AGENT(\{.*\})/.exec(prompt)?.[1] ?? '{}');
const seen = Object.fromEntries(['ANTHROPIC_API_KEY', 'OPENAI_API_KEY', 'LICTOR_SESSION', 'CLAUDE_CODE_GIT_BASH_PATH', 'PARITY_MARK'].map((name) => [name, process.env[name]]));
if (!order.silent) process.stdout.write(`${JSON.stringify({ args: process.argv.slice(2), prompt, cwd: process.cwd(), env: seen })}\n`);
await wait(200); // 2 つの出力の順が、受け取る側の都合で入れ替わらないように
if (order.stderr) process.stderr.write(order.stderr);
await wait(200);
for (const line of order.lines ?? []) process.stdout.write(`${line}\n`);
await wait(order.sleepMs ?? 200); // Node 版が、終わりの要約を書き出す前に全部をファイルへ移し終えるように
if (order.kill) process.kill(process.pid, order.kill);
process.exitCode = order.exit ?? 0;
