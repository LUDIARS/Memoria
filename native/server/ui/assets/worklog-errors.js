// ログ > エラー: このブラウザの画面で起きた失敗を並べる
import { enhance } from './ui.js';
import { pageErrors } from './page-errors.js';

function row({ at, kind, path }) {
  const time = document.createElement('span');
  time.className = 'time';
  time.textContent = new Date(at).toLocaleString('ja-JP');
  const what = document.createElement('b');
  what.textContent = kind;
  const where = document.createElement('code');
  where.textContent = path;
  const item = document.createElement('li');
  item.append(time, ' ', what, ' ', where);
  return item;
}

enhance('#page-errors', (part) => {
  const errors = pageErrors();
  part.hidden = errors.length === 0;
  part.querySelector('ul').replaceChildren(...errors.map(row));
});
