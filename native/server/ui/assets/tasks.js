// タスク: 札をつまんで落とすと済みになる。期日の「今日・明日・今週末」
import { enhance } from './ui.js';

let dragged = null;

function endDrag() {
  dragged = null;
  document.body.classList.remove('dragging-task');
}

enhance('[data-task]', (card) => {
  card.draggable = true;
  card.addEventListener('dragstart', (event) => {
    dragged = card;
    event.dataTransfer.setData('text/plain', card.id);
    event.dataTransfer.effectAllowed = 'move';
    // つまんだその時に画面が変わると、ブラウザがやめてしまうことがある
    setTimeout(() => { if (dragged) document.body.classList.add('dragging-task'); });
  });
  card.addEventListener('dragend', endDrag);
});

enhance('#task-drop', (area) => {
  area.addEventListener('dragover', (event) => {
    if (!dragged) return;
    event.preventDefault();
    area.classList.add('over');
  });
  area.addEventListener('dragleave', () => area.classList.remove('over'));
  area.addEventListener('drop', (event) => {
    event.preventDefault();
    area.classList.remove('over');
    dragged?.querySelector('form[action$="/done"]').requestSubmit();
    endDrag();
  });
});

enhance('[data-due]', (button) => {
  button.addEventListener('click', () => { button.form.elements.due_at.value = button.dataset.due; });
});
