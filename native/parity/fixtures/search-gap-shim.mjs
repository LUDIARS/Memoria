// Node 版の、GitHub の検索の間に置く 2.5 秒を縮める (C++ 版は MEMORIA_GITHUB_SEARCH_GAP_MS で変えられる)
const GAP_MS = 2_500;
const realSetTimeout = globalThis.setTimeout;
globalThis.setTimeout = (work, ms, ...args) => realSetTimeout(work, ms === GAP_MS ? Number(process.env.MEMORIA_GITHUB_SEARCH_GAP_MS) : ms, ...args);
