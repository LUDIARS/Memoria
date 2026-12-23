// Node 版の web-push が送る要求を、偽の Push サービスへ向ける (web-push は宛先の URL へ直接 https でつなぐ)
import http from 'node:http';
import https from 'node:https';

const realRequest = https.request;
https.request = (options, ...rest) => {
  const base = process.env.MEMORIA_PUSH_SERVICE_BASE;
  if (!base || options?.headers?.TTL === undefined) return realRequest(options, ...rest);
  const { hostname, port, pathname } = new URL(base);
  return http.request({ ...options, hostname, port, path: pathname.replace(/\/$/, '') + options.path }, ...rest);
};
