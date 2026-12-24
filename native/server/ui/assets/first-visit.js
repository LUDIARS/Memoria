// この端末で初めて開いたとき、はじめての案内へ誘う。どの画面でも読み込む
import { openPart } from './ui.js';

const KEY = 'memoria.tutorial.shown';		// 前の画面と同じ場所。もう見た端末には出さない

/** 覚えておけない端末 (プライベートブラウズなど) では、開くたびに出てしまうので誘わない */
function isFirstVisit() {
  try {
    if (localStorage.getItem(KEY)) return false;
    localStorage.setItem(KEY, '1');
    return true;
  } catch {
    return false;
  }
}

if (isFirstVisit() && !location.pathname.startsWith('/ui/tutorial')) openPart('/ui/tutorial/invite', ['popup'], { push: false }).catch(() => {});
