// Node 版の Steam への要求を、偽の相手へ向ける (Node 版は宛先を変えられない)
const { MEMORIA_STEAM_API_BASE: webApi, MEMORIA_STEAM_STORE_BASE: store } = process.env;
const realFetch = globalThis.fetch;
globalThis.fetch = (url, init) => realFetch(typeof url === 'string' ? url.replace('https://api.steampowered.com', webApi).replace('https://store.steampowered.com', store) : url, init);
