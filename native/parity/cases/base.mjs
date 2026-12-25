// 骨組み: 健康確認・見出し・CORS・404・画面のファイル・失敗の記録
import { createRequire } from 'node:module';

const { version } = createRequire(import.meta.url)('../../../server/package.json');
const longToken = 'a'.repeat(45);

// 無い .js と .css にも、Node 版は画面のファイルと同じ見出しを付ける。C++ 版は、ほかの 404 と同じにする
const likeOther404 = (headers) => ({ ...headers, 'cache-control': 'no-store' });

// 拡張が PUT も送るので、C++ 版は使えるやり方に足す
const withPut = (headers) => ({ ...headers, 'access-control-allow-methods': 'GET,POST,PUT,PATCH,DELETE,OPTIONS' });
// 紹介は、動いている版と、いつでも答える死活の口を指す
const runningService = (json) => ({ ...json, version, health: '/api/health' });

export const requests = [
  { path: '/api/health' },
  { path: '/api/health', method: 'HEAD' },
  { path: '/api/health/' },
  { path: '/api/health', method: 'OPTIONS', intendedHeaders: withPut },
  { path: '/api/health', method: 'OPTIONS', headers: { 'access-control-request-headers': 'content-type, X-Test' }, intendedHeaders: withPut },
  { path: '/nothing', method: 'OPTIONS' },
  { path: '/api/health', method: 'POST', body: { a: 1 } },
  { path: '/.well-known/corpus-service.json', intended: runningService },
  // / の直下のファイル。/ そのものと、前の画面のファイルは C++ 版では違う (ui-entry.mjs)
  { path: '/icon-192.svg', method: 'HEAD' },
  { path: '/icon-192.svg', headers: { range: 'bytes=0-9' } },
  { path: '/icon-512.svg' },
  { path: '/icon-maskable.svg' },
  { path: '/manifest.webmanifest' },
  { path: '/favicon.svg' },
  { path: '/sw.js' },
  { path: '/nothing.js', intendedHeaders: likeOther404 },
  { path: '/src/' },
  { path: `/api/nothing/${longToken}/x?token=secret` },
  { path: '/api/%E6%97%A5%E8%A8%98%2Fa%25b%zz' },
  // 同じ端末だけに見せる経路。名前を付け替えたもの・ほかのページからのものは通さない
  { path: '/api/health', headers: { host: 'evil.example' } },
  { path: '/', headers: { host: 'evil.example:5180' } },
  { path: '/api/health', headers: { host: 'localhost:5180' } },
  { path: '/api/health', headers: { host: 'LOCALHOST.' } },
  { path: '/api/health', headers: { host: '[::1]:5180' } },
  { path: '/api/health', headers: { host: '127.0.0.1:5180', origin: 'http://127.0.0.1:5180' } },
  { path: '/api/health', headers: { host: '127.0.0.1:5180', origin: 'http://127.0.0.1:5181' } },
  { path: '/api/health', headers: { host: '127.0.0.1:5180', origin: 'null' } },
  { path: '/api/health', headers: { host: '127.0.0.1:5180', origin: 'chrome-extension://abcdef' } },
  { path: '/api/health', headers: { host: 'memoria.ai-run-do.com', origin: 'https://memoria.ai-run-do.com', 'x-forwarded-proto': 'https' } },
  { path: '/api/health', headers: { host: 'memoria.ai-run-do.com', origin: 'https://memoria.ai-run-do.com' } },
  { path: '/api/health', headers: { host: 'memoria.ai-run-do.com', origin: 'https://other.example', 'x-forwarded-proto': 'https' } },
  // 最後に、ここまでの失敗の記録を読む
  { path: '/api/error-log' },
  { path: '/api/error-log', headers: { host: 'evil.example' } },
];
