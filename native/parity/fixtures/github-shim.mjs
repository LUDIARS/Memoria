// Node 版の GitHub への要求を、偽の相手へ向ける (Node 版は宛先を変えられない)
import dns from 'node:dns/promises';
import http from 'node:http';
import https from 'node:https';
import { syncBuiltinESMExports } from 'node:module';

const OFFICIAL = 'api.github.com';
const base = process.env.MEMORIA_GITHUB_API_BASE;

const realFetch = globalThis.fetch;
globalThis.fetch = (url, init) => realFetch(typeof url === 'string' ? url.replace(`https://${OFFICIAL}`, base) : url, init);

// 更新の監視は fetch を使わず、名前を引いてから https.request でつなぐ
const [realLookup, realRequest] = [dns.lookup, https.request];
dns.lookup = (host, options) => (host === OFFICIAL ? Promise.resolve([{ address: new URL(base).hostname, family: 4 }]) : realLookup(host, options));
https.request = (url, options, callback) => (url.hostname === OFFICIAL
  ? http.request(new URL(url.pathname + url.search, base), { ...options, lookup: undefined }, callback)
  : realRequest(url, options, callback));
syncBuiltinESMExports();
