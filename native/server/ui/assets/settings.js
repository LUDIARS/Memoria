// 設定 > AI / モデル: 選んだ LLM のモデルだけを選べるようにする。設定 > プライバシー: デスクトップ版の窓の中でだけ、自動起動を出す
import { enhance, notify } from './ui.js';

enhance('select[data-models-of]', (models) => {
  const provider = models.form.elements[models.dataset.modelsOf];
  const groups = [...models.querySelectorAll('optgroup')];
  const written = models.querySelector(':scope > option:not([value=""])');		// 一覧に無い、手で入れたモデル
  const first = provider.value;
  const sync = () => {
    for (const group of groups) group.hidden = group.disabled = group.dataset.provider !== provider.value;
    if (written) written.hidden = written.disabled = provider.value !== first;
    const chosen = models.selectedOptions[0];
    if (chosen?.disabled || chosen?.parentElement.disabled) models.value = '';
  };
  provider.addEventListener('change', sync);
  sync();
});

enhance('#desktop', async (panel) => {
  const desktop = window.memoria;
  if (!desktop?.getAutoLaunch) return;
  const box = panel.querySelector('input');
  try {
    box.checked = Boolean(await desktop.getAutoLaunch());
    panel.hidden = false;
  } catch {
    return;
  }
  box.addEventListener('change', () => {
    desktop.setAutoLaunch(box.checked).catch((error) => {
      box.checked = !box.checked;
      notify(`自動で起動する設定を変えられませんでした: ${error.message}`, true);
    });
  });
});
