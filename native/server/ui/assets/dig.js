// ディグの問いの欄: Ctrl (⌘) + Enter で送る。語の窓から来たときは、下書きの終わりから書き始める
import { enhance } from './ui.js';

enhance('textarea[data-send-keys]', (field) => {
  field.addEventListener('keydown', (event) => {
    if (event.key !== 'Enter' || !(event.ctrlKey || event.metaKey)) return;
    event.preventDefault();
    field.form.requestSubmit();
  });
  if (!field.autofocus) return;
  field.focus();
  field.setSelectionRange(field.value.length, field.value.length);
});
