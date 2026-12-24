// ニュース: 記事を開いたら、既読にする。札の「既読にする」と同じフォームを送る (既読のものには、そのフォームが無い)
import { enhance } from './ui.js';

enhance('.news h3 a', (title) => {
  const markRead = () => title.closest('.news').querySelector('.mark-read')?.requestSubmit();
  title.addEventListener('click', markRead);
  title.addEventListener('auxclick', (event) => { if (event.button === 1) markRead(); });		// 中のボタンで開いたとき
});
