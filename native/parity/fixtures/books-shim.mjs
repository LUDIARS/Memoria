// Node 版の書誌の相手 (Google Books・国会図書館・openBD・楽天) への要求を、偽の相手へ向ける (Node 版は宛先を変えられない)
import dns from 'node:dns/promises';
import http from 'node:http';
import https from 'node:https';
import { syncBuiltinESMExports } from 'node:module';

const services = {
  'www.googleapis.com': process.env.MEMORIA_GOOGLE_BOOKS_BASE, 'ndlsearch.ndl.go.jp': process.env.MEMORIA_NDL_SEARCH_BASE,
  'api.openbd.jp': process.env.MEMORIA_OPENBD_BASE, 'app.rakuten.co.jp': process.env.MEMORIA_RAKUTEN_BOOKS_BASE,
};
const { lookup } = dns;
dns.lookup = (host, options) => (services[host] ? Promise.resolve([{ address: new URL(services[host]).hostname, family: 4 }]) : lookup(host, options));
const { request } = https;
https.request = (url, options, callback) => {
  const base = url instanceof URL && services[url.hostname];
  return base ? http.request(new URL(`${base}${url.pathname}${url.search}`), options, callback) : request(url, options, callback);
};
syncBuiltinESMExports();
