// 食事の写真を選ぶと、1 枚ずつ登録のフォームを窓に出す。送るのは ui.js のふつうのフォーム
import { enhance, notify, openPart } from './ui.js';

const MAX_PHOTO_BYTES = 12 * 1024 * 1024;		// Memoria が受け取る上限

let waiting = [];		// 先頭が、いま確かめている写真
let total = 0;
let preview = '';

function forget() {
  waiting = [];
  URL.revokeObjectURL(preview);
}

function openForm() {
  if (waiting.length === 0) return forget();
  openPart('/ui/meals/new/photo', ['popup'], { push: false }).catch((error) => {
    forget();
    notify(error.message, true);
  });
}

function goNext() {
  waiting.shift();
  openForm();
}

enhance('input[data-photos]', (input) => input.addEventListener('change', () => {
  const chosen = [...input.files];
  const photos = chosen.filter((file) => file.type.startsWith('image/') && file.size <= MAX_PHOTO_BYTES);
  if (photos.length < chosen.length) notify(`${chosen.length - photos.length} 個は、写真でないか 12 MB より大きいので、除きました`, true);
  input.value = '';		// 同じ写真をもう一度選べるように
  if (photos.length === 0) return;
  waiting = photos;
  total = photos.length;
  openForm();
}));

enhance('form[data-photo-form]', (form) => {
  if (waiting.length === 0) return;		// この画面を直に開いたときは、フォームの中で選ぶ
  const files = new DataTransfer();
  files.items.add(waiting[0]);
  form.elements.photo.files = files.files;
  form.querySelector('[data-choose]').hidden = true;

  URL.revokeObjectURL(preview);
  preview = URL.createObjectURL(waiting[0]);
  const image = form.querySelector('[data-preview]');
  image.src = preview;
  image.hidden = false;
  image.addEventListener('error', () => { image.hidden = true; });		// HEIC など、ブラウザが出せない形

  if (total > 1) form.querySelector('[data-progress]').textContent = `${total - waiting.length + 1} / ${total} 枚目`;
  const skip = form.querySelector('[data-skip]');
  skip.hidden = waiting.length < 2;
  skip.addEventListener('click', goNext);
});

// 登録できると、ui.js が窓を空のものに差し替える → 次の写真へ。× や Esc では差し替わらずに隠れる → 残りもやめる
enhance('#popup', (popup) => {
  if (popup.hidden && waiting.length > 0) goNext();
  new MutationObserver(() => { if (popup.hidden) forget(); }).observe(popup, { attributes: true, attributeFilter: ['hidden'] });
});
