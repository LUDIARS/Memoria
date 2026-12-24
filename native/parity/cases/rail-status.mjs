// 関東の運行情報の控え。相手へ聞くのは起動のときだけなので、ページの読み方は llm.mjs の rail-and-home で数多く比べる
import { startOpenDataPair } from '../lib/fake-open-data.mjs';
import { railPage } from '../rail-and-home-samples.mjs';

const HTML = { 'content-type': 'text/html; charset=utf-8' };
const page = (more) => ({ text: railPage(), headers: HTML, ...more });
const settled = { path: '/api/rail-status/kanto', until: ({ status }) => status !== 'pending' };
const suite = (answer) => ({ setup: () => startOpenDataPair({ rail: [answer] }), requests: [settled, { ...settled, headers: { origin: 'https://evil.test' } }, { ...settled, path: '/api/rail-status/kanto/' , until: undefined }, { ...settled, path: '/api/rail-status', until: undefined }] });

export const { setup, requests } = suite(page());
export const variants = Object.entries({
  'not-found': page({ status: 404 }), redirect: page({ status: 302, headers: { ...HTML, location: '/login' } }), 'not-html': page({ headers: { 'content-type': 'text/plain' } }), 'no-type': page({ headers: { 'content-type': '' } }),
  'too-large': page({ text: `${railPage()}${' '.repeat(2 * 1024 * 1024)}` }), login: page({ text: '<h1>ログイン</h1>' }), unreachable: 'hang up',
}).map(([name, answer]) => ({ name, ...suite(answer) }));
