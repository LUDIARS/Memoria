# デスクトップ版 (memoria-desktop)

## 概要

Win32 の窓に WebView2 で本体の画面を出し、タスクバーの隅に常駐する。画面は本体のものをそのまま使う。
起動と終了の流れ、引数、環境変数、作りの一覧は [native/desktop/README.md](../../native/desktop/README.md) にある。ここには、実装が守ることだけを書く。

## WebView2 との受け渡し

実装は `native/desktop/src/windows/com_callback.hpp`。

- WebView2 の呼び戻し (COM の `Invoke`) は、C++ の関数を包んで渡す。包んだものは参照の数で寿命が決まり、数が 0 になったら自分を消す。
- 呼び戻しの中の例外は COM を越えて投げない。記録に残して `E_FAIL` を返す。
- 新しい WebView2 Runtime にしか無い機能は、使う前にその機能の口 (interface) があるかを `QueryInterface` で聞く。無ければ、その設定だけを飛ばして動き続ける。
  いま聞いているのは、背景の色、ブラウザのショートカットキー、自動入力などの設定、横の操作での移動。

## 窓と画面の境目

開く番地、`window.memoria` を作る所、断る頼みは [README の「窓と画面の境目」](../../native/desktop/README.md) を正とする。

## シェア可能か

🏠 local-only。窓の大きさと WebView2 のデータは、この PC の `%LOCALAPPDATA%\MemoriaDesktop` だけに残る。
