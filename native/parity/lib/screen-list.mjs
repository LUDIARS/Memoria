// 開いて確かめる画面の番地を集める。始めの番地から、画面の中のリンクをたどる (一覧だけでなく、直す画面や手引きも漏らさないため)。
// 番号と日付だけが違うもの、見たことのあるクエリの組み合わせだけのものは、同じ画面とみなす
const MOST_SCREENS = 120;
const DIFFERENT_ONLY_BY = /\d{4}-\d{2}-\d{2}|\d+/g;

const decoded = (text) => text.replaceAll('&amp;', '&').replaceAll('&quot;', '"').replaceAll('&#39;', "'");

/** まだ見ていないパスか、そのパスでまだ見ていないクエリの名前があれば、新しい画面。見たことにする */
function isNew(seen, address) {
  const url = new URL(address, 'http://localhost');
  const path = url.pathname.replace(DIFFERENT_ONLY_BY, '#');
  const names = seen.get(path);
  if (!names) {
    seen.set(path, new Set(url.searchParams.keys()));
    return true;
  }
  const fresh = [...url.searchParams.keys()].filter((name) => !names.has(name));
  for (const name of fresh) names.add(name);
  return fresh.length > 0;
}

function linksIn(html) {
  const found = [];
  for (const [tag, address] of html.matchAll(/<a\b[^>]*?\bhref="(\/ui\/[^"#]*)[^>]*>/g)) if (!/\bdownload\b/.test(tag)) found.push(decoded(address));
  return found;
}

/**
 * starts と、そこからたどれる画面の番地 (starts が先)。isWanted(番地) が偽のリンクはたどらない。
 * 開けない画面へのリンクは problems に入れる
 */
export async function listScreens(base, starts, isWanted) {
  const screens = [...starts];
  const seen = new Map();
  for (const start of starts) isNew(seen, start);
  const problems = [];
  for (let next = 0; next < screens.length; next += 1) {
    const response = await fetch(new URL(screens[next], base));
    const html = await response.text();
    if (!response.ok) problems.push(`${screens[next]}: リンクをたどると ${response.status}`);
    for (const address of linksIn(html)) {
      if (isWanted(address) && isNew(seen, address)) screens.push(address);
    }
    if (screens.length > MOST_SCREENS) throw new Error(`画面が多すぎます。番地の増え方を確かめる: ${screens.slice(-5).join(' ')}`);
  }
  return { screens, problems };
}
