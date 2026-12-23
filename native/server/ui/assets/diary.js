// 日記 > AI ノートをまとめて生成: 並んでいる日を、古い順に 1 日ずつ作る。1 日ぶんはどの日にもあるフォームと同じ要求を送る
import { enhance, fetchPage } from './ui.js';

enhance('#make-notes', (bar) => {
  const [start, stop, progress] = ['.start', '.stop', '.progress-text'].map((selector) => bar.querySelector(selector));
  const forms = [...bar.parentElement.querySelectorAll('.make-note')];
  bar.hidden = forms.length === 0;
  let wantsStop = false;

  stop.addEventListener('click', () => {
    wantsStop = true;
    progress.textContent = 'いまの日が終わったら止まります…';
  });
  start.addEventListener('click', async () => {
    wantsStop = false;
    start.hidden = true;
    stop.hidden = false;
    const count = { done: 0, failed: 0 };
    for (const form of forms) {
      if (wantsStop || !bar.isConnected) break;		// 期間を変えたら、前の並びの続きは作らない
      if (form.dataset.made) continue;
      progress.textContent = `${count.done + count.failed + 1} / ${forms.length} 日目を生成中…`;
      const result = form.closest('li').querySelector('.result');
      result.textContent = '生成中…';
      try {
        const { page } = await fetchPage(form.action, { method: 'POST', body: new URLSearchParams() });
        result.textContent = `✅ ${page.querySelector('#notices .notice')?.textContent ?? '生成しました'}`;
        form.dataset.made = 'true';
        count.done += 1;
      } catch (error) {
        result.textContent = `⚠️ ${error.message}`;
        count.failed += 1;
      }
    }
    start.hidden = false;
    stop.hidden = true;
    progress.textContent = `${wantsStop ? '停止しました' : '終わりました'}: 成功 ${count.done} 日 / 失敗 ${count.failed} 日`;
  });
});
