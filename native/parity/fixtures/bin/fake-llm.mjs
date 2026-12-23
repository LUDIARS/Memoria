#!/usr/bin/env node
// 見比べ用の偽の LLM の CLI。claude・codex・gemini という名前で置く。受け取ったものを <置き場>/../calls.jsonl へ残し、
// 依頼文の 1 行目の指示 (JSON) のとおりに振る舞う: { "stdout", "stderr", "exit", "sleepMs", "kill", "fill" (この長さだけ出す) }
import { appendFileSync } from 'node:fs';
import { basename, dirname, join } from 'node:path';
import { text } from 'node:stream/consumers';

const stdin = await text(process.stdin);
appendFileSync(join(dirname(process.argv[1]), '..', 'calls.jsonl'),
  `${JSON.stringify({ cli: basename(process.argv[1]), args: process.argv.slice(2), stdin, cwd: process.cwd(), env: process.env })}\n`);
const { stdout = `返事 (${basename(process.argv[1])})\n`, stderr = '', exit = 0, sleepMs = 0, kill, fill = 0 } = stdin.startsWith('{') ? JSON.parse(stdin.split('\n')[0]) : {};
if (sleepMs) await new Promise((resolve) => setTimeout(resolve, sleepMs));
if (kill) process.kill(process.pid, kill);
process.exitCode = exit;
process.stderr.write(stderr);
process.stdout.write(fill ? 'x'.repeat(fill) : stdout);
