// Node 版の検索エンジンへの要求を、偽の相手へ向ける (Node 版は宛先を変えられない)
const realFetch = globalThis.fetch;
const sites = { 'https://html.duckduckgo.com': process.env.MEMORIA_DUCKDUCKGO_BASE, 'https://www.bing.com': process.env.MEMORIA_BING_BASE };
globalThis.fetch = (url, init) => {
  const site = typeof url === 'string' && Object.keys(sites).find((origin) => url.startsWith(origin));
  return realFetch(site ? url.replace(site, sites[site]) : url, init);
};
