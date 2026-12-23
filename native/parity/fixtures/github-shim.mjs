// Node 版の GitHub への要求を、偽の相手へ向ける (Node 版は宛先を変えられない)
const realFetch = globalThis.fetch;
globalThis.fetch = (url, init) => realFetch(typeof url === 'string' ? url.replace('https://api.github.com', process.env.MEMORIA_GITHUB_API_BASE) : url, init);
