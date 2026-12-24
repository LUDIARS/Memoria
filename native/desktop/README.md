# memoria-desktop (Windows)

`desktop/` (Electron) の C++ 版。Win32 の窓に WebView2 で `http://localhost:<番号>/` を出し、タスクバーの隅に常駐する。
画面は本体 (`memoria-server`) のものをそのまま使う。Mac と Linux の版は作らない (計画は [cpp-port.md](../../spec/plan/cpp-port.md) の 5.1)。

## 動き

1. 2 つ目に起こしたものは、先にいる窓を前へ出して終わる
2. `MEMORIA_PORT` (既定 5180) で誰かが答えていれば、それにつなぐ。いなければ `memoria-server` を子として起こし、答えるまで 25 秒待つ
3. 常駐の印を出し、窓を出す (`--hidden` なら印だけ)。答えないときは、わけを窓に出し、2 秒ごとに見て、答えたら自動で開く
4. × は隠すだけ。印のクリックで戻る。右クリックのメニューは「Memoria を開く」「ログイン時に自動起動」「Memoria を終了」
5. 終わるときは、自分で起こした本体に Ctrl+Break を送り、8 秒まで待ってから止める。先からいた本体には触らない。
   落ちたり強制終了されたりしても、本体と、本体が起こしたものは残らない (Job Object)
6. 起動して最初に画面が出たとき、いまの WiFi の名前で作業場所のチェックインを 1 度頼む

| 引数 | 働き |
|---|---|
| `--hidden` | 窓を出さずに常駐する (ログインしたときの自動起動が使う) |
| `--devtools` | 開発者ツール・右クリック・再読み込みのキーを使えるようにする |
| `--smoke` | 確かめ用 (下) |

| 環境変数 | 無いときに探す順 |
|---|---|
| `MEMORIA_SERVER_BIN` | 隣の `memoria-server.exe` → 同じビルドの `server/` |
| `MEMORIA_SERVER_DIR` (本体の作業フォルダ) | 隣の `server/` → リポの中のビルドなら、リポの `server/` |

本体の DB は、本体を直に起こしたときと同じく作業フォルダの `../data` (`MEMORIA_DATA` で変えられる)。窓の大きさと WebView2 のデータは `%LOCALAPPDATA%\MemoriaDesktop`、自動起動は `HKCU\…\Run` の `MemoriaDesktop`。どちらも利用者の権限だけで動く。
記録は標準出力に出る。ファイルに残すなら `LOG_DIR` を決めて起こす (本体と共通)。

## 窓と画面の境目

- 窓が開くのは `http://localhost:<番号>` だけ。ほかの番地と新しい窓は既定のブラウザへ渡す (http と https だけ。それ以外は開かない)
- `window.memoria` は、その番地の、一番外の画面にだけ作る。依頼も、届くたびに番地・大きさ・形を確かめる
- 中の枠 (地図など) からの、通知や位置情報の頼みは断る

`window.memoria` の口は Electron 版 (`desktop/src/preload.ts`) と同じ: `getAutoLaunch`・`setAutoLaunch`・`getServerPort`・`hide`・`quit`・`getCurrentWifiInfo`。

## 作り

`src/` は OS に触らない判断で、どの OS でも作って `memoria_desktop_tests` で確かめる。`src/windows/` は Win32 と WebView2 に触る所で、Windows だけで作る。

| 所 | 役目 |
|---|---|
| `page_address` | 自分の番地か、ブラウザへ渡すか |
| `page_bridge` | `window.memoria` の JS と、依頼と返事 |
| `server_layout`・`own_server` | 本体を探す・答えるか見る・WiFi のチェックイン |
| `window_placement`・`window_notice`・`login_command`・`launch_options` | 窓の大きさの覚え・画面の代わりの文・自動起動のコマンド・引数 |
| `windows/desktop_app` | 組み立て |
| `windows/server_supervisor`・`server_process` | 本体の見張り・子プロセスと Job Object |
| `windows/web_page*`・`com_callback` | WebView2 と、その呼び戻し |
| `windows/main_window`・`tray_icon`・`single_instance`・`login_item` | 窓・常駐の印・二重起動の防止・自動起動の登録 |
| `windows/smoke_run`・`smoke_folder` | `--smoke` |

## 部品

[Microsoft.Web.WebView2](https://www.nuget.org/packages/Microsoft.Web.WebView2/1.0.4258.31) 1.0.4258.31 (BSD 3 条項)。NuGet の公式の配布物を、SHA-256 を確かめて構成のときに取る。
使うのは見出しと静的なローダーだけで、WIL などは入れない。手元の展開先を使うなら `-DFETCHCONTENT_SOURCE_DIR_MEMORIA_WEBVIEW2=<dir>`。
配るときは、ビルドが隣に作る `licenses/` (ライセンスの写し) も付ける。画面を描く WebView2 Runtime は Windows 11 に入っている。無い PC では、窓にその旨を出す。

## 確かめ方

- `memoria_desktop_tests`: 判断の単体テスト (どの OS でも)
- `memoria-desktop --smoke`: 空いている番号と一時フォルダで本物の本体を起こし、WebView2 で設定の画面を開き、`window.memoria` の答え・画面の「デスクトップアプリ」の欄・
  よその番地へ動かないこと・本体が終了コード 0 で止まることを確かめる。利用者の設定・DB・自動起動の登録には触らない。
  ctest には `-DMEMORIA_DESKTOP_SMOKE_TEST=ON` のときだけ入る (CI の Windows の job)
- 人が見る所 (本社PC): 窓と印の見た目、日本語の文字、画面の細かさの違う 2 枚の間の移動、ログインしたときの自動起動、ログオフ
