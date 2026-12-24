// 狭い画面では、よく使うタブ 4 つだけを並べ、残りを「⋯」に入れる。画面が描かれる前に並べるので、タブのすぐ後ろで読み込む (module にしない)
(() => {
  const KEY = 'memoria.tabUsage.v1';		// 前の画面と同じ場所。使った回数を引き継ぐ
  const SHOWN = 4;
  // まだ使った記録が無いときの順。1 度でも開いたタブより前には来ない
  const FIRST = ['database', 'dig', 'diary', 'notes', 'trends', 'ai', 'queue'];
  const bar = document.getElementById('tabs');
  const strip = bar.querySelector('.tabs-scroll');
  const more = bar.querySelector('.tab-more');
  const menu = more.querySelector('.tab-more-menu');
  const all = [...strip.querySelectorAll('.tab')];
  const active = all.find((tab) => tab.classList.contains('active'));

  const read = () => {
    try { return JSON.parse(localStorage.getItem(KEY)) || {}; } catch { return {}; }
  };
  const used = read();
  if (active) {
    // 「⋯」から開いたタブは、いちばん左へ
    const last = sessionStorage.getItem(KEY);
    if (last === active.dataset.tab) used[last] = Math.max(0, ...Object.values(used).filter(Number.isFinite)) + 1;
    else used[active.dataset.tab] = (used[active.dataset.tab] || 0) + 1;
    try { localStorage.setItem(KEY, JSON.stringify(used)); } catch { /* 使った回数を覚えられないだけ */ }
  }
  sessionStorage.removeItem(KEY);

  const score = (tab) => (used[tab.dataset.tab] || 0) + (FIRST.includes(tab.dataset.tab) ? (FIRST.length - FIRST.indexOf(tab.dataset.tab)) / 1000 : 0);
  const narrow = matchMedia('(max-width: 760px)');

  function arrange() {
    more.open = false;
    strip.append(...all);
    more.hidden = !narrow.matches;
    if (!narrow.matches) return;
    const shown = [...all].sort((a, b) => score(b) - score(a)).slice(0, SHOWN);
    if (active && !shown.includes(active)) shown[SHOWN - 1] = active;
    menu.append(...all.filter((tab) => !shown.includes(tab)));
  }

  arrange();
  // タブが 2 段になっても、右の枠がその下に隠れないように
  new ResizeObserver(() => document.documentElement.style.setProperty('--tabs-height', `${bar.offsetHeight}px`)).observe(bar);
  narrow.addEventListener('change', arrange);
  menu.addEventListener('click', (event) => {
    const tab = event.target.closest('.tab');
    if (tab) sessionStorage.setItem(KEY, tab.dataset.tab);
  });
  document.addEventListener('click', (event) => {
    if (!more.contains(event.target)) more.open = false;
  });
})();
