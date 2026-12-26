# C++ 移行の引き継ぎ

続きをやる人が最初に読む。計画は [cpp-port.md](cpp-port.md)、元の一覧は [cpp-port-inventory.md](cpp-port-inventory.md)。
段を 1 つ終えるたびに、この文書を今の状態に直す。

## いまの状態

| 段 | 状態 |
|---|---|
| 位置情報の常駐 (`memoria-owntracks`) | 済 (PR #2)。Windows の実機確認だけ残る |
| A0 土台 | **済**: Portus / Lapilli / Lorica を submodule に、C++23、SQLite を Node 版と同じ実体に、CI (`native.yml`) |
| A1 DB | **済**: `native/server/src/db/` と `memoria-server migrate --data <dir>`。CI (`parity.yml`) が Node 版の作る DB と見比べる |
| A2 骨組み | **済**: `memoria-server` が起動し、健康確認・失敗の記録・画面のファイルに答える。`native/parity/http.mjs` が両方の応答を比べる |
| B1 設定と小さな表 | **済**: 手引き・プライバシー・地図の鍵・受け口の鍵・拡張の規則・実装メモ・通知の購読・在席・鮮度・ロードマップ。残りは、目標の評価 → D1 |
| B2 ブックマーク | **済**: 保存・一覧・編集・HTML・書き出しと取り込み・スマホの共有と、外の URL を安全に取る部品 (`net/`)、HTML の読み取り (`html/`)、文字コード (`charset/`)。要約は C2 |
| B3 閲覧の記録と傾向 | **済**: 拡張からの知らせ (`/api/access`)・未保存の訪問・候補・作業ログのブラウジング (`browsing/`)、傾向 (`trends/`。GitHub のコミット数も)、活動の記録の受け口と一覧 (`activity/events`)、稼働の記録を見る口 (`uptime/`)、外から届く記録の具合 (`external_sources/`)、おすすめの履歴・印・始めと取り消し (`recommendations/`)。 |
| B4 活動 | **済**: 使ったアプリ・遊んだゲーム・仕事の時間と控えの設定 (`activity/`)、アプリの辞書の口と分類し直し (`applications/routes`)、Steam の控えと名前引き (`steam/`)、作業一覧のリポ (`repo_watch/`)、稼働の記録と `heartbeat.json` を書くほう (`uptime/tracker`)、決まった間隔で動く部品 (`runtime/periodic_task`)。残りは、前面の窓を読む所 (`activity/system_foreground.cpp`) を Windows の実機で確かめること |
| B5 位置 | **済**: 端末からの受信 (`/api/locations/ingest`)・一覧・圧縮・削除・画面へ流す WebSocket (`locations/`)、作業場所・チェックイン・仕事のまとまり (`workplaces/`)、この PC の WiFi と有線 (`wifi/`)。MQTT で届く位置は E1 |
| B6 移動 | **済**: 駅の検索・乗車の記録・GPS からの乗車の検出 (起動の 30 秒後と 1 時間ごと)・駅の一覧の取り込み (`transit/`)、場所の名前 (`place_names/`。届いた点、起動の 5 秒後に 100 件、`resolve-all`)、周りの WiFi からの位置 (`wifi/locator`。Windows だけ)。残りは、`netsh wlan show networks` を読む所を Windows の実機で確かめること |
| C1 LLM と待ち行列 | **済**: `/api/llm/config`・`/api/queue`・`/api/queue/items`・`/api/maps/config/auto-fetch`、LLM の呼び出し (`llm/`)、待ち行列の骨組み (`jobs/`)、鍵で守る経路の条件。行列の仕事の中身は C2・C3・C5・C6 で入れる |
| C1 LLM と待ち行列 | **済**: `/api/llm/config`・`/api/queue`・`/api/queue/items`・`/api/maps/config/auto-fetch`、LLM の呼び出し (`llm/`)、待ち行列の骨組み (`jobs/`)、鍵で守る経路の条件。行列の仕事の中身は C2・C3・C5・C6 で入れる |
| C2 要約と辞書 | **済**: 本文の取り出し・ブックマークの要約 (起動時の積み直しも)・ページ情報・ドメインの辞書 (`/api/domains*`)・アプリの分類。`url-preview.ts` の `fetchUrlPreview` は、Node 版のどこからも呼ばれていないので移していない |
| C2 要約と辞書 | **済**: 本文の取り出し・ブックマークの要約 (起動時の積み直しも)・ページ情報・ドメインの辞書 (`/api/domains*`)・アプリの分類。`url-preview.ts` の `fetchUrlPreview` は、Node 版のどこからも呼ばれていないので移していない |
| C3 ディグ・ワードクラウド・辞書・おすすめ | **済**: ディグ (`dig/`。検索結果のページ → 下見 → 本調査の 3 段階)、ワードクラウド (`word_clouds/`)、用語の辞書と除外語 (`dictionary/`)、おすすめを作る中身 (`recommendations/{analysts,materials,synthesis,maker}`)。 |
| C3 ディグ・ワードクラウド・辞書・おすすめ | **済**: ディグ (`dig/`。検索結果のページ → 下見 → 本調査の 3 段階)、ワードクラウド (`word_clouds/`)、用語の辞書と除外語 (`dictionary/`)、おすすめを作る中身 (`recommendations/{analysts,materials,synthesis,maker}`)。 |
| C3 ディグ・ワードクラウド・辞書・おすすめ | **済**: ディグ (`dig/`。検索結果のページ → 下見 → 本調査の 3 段階)、ワードクラウド (`word_clouds/`)、用語の辞書と除外語 (`dictionary/`)、おすすめを作る中身 (`recommendations/{analysts,materials,synthesis,maker}`)|
| C4 日記の材料 | **済**: 1 日の集計 (`diary/day_metrics` と、その下の `*_summary`)、しおり・ディグの一覧、日記の行と大きな列のファイル (`diary/entries`・`sidecars`)、外部節 (`diary/sections`)、GitHub の 1 日のコミット (`github/day_commits`) と鍵の確かめ (`github/token_check`)、`/api/diary*`・`/api/weekly*` のうち LLM を使わない経路 |
| C5 日記と週報の生成 | **済**: 日記の仕事 (`diary/diary_jobs`)、依頼文 (`work_content`・`highlights`・`weekly_text` と、材料の文 `material_text`・`activity_text`)、週報 (`weekly_jobs`)、天気の節 (`weather_section`)、時刻の起動 (`diary/schedule`)、起動時の積み直し、`…/generate`。残りは、`lib/scheduler` のうち日記と週報のほかの予定 → それぞれの段 |
| C6 食事 | **済**: `/api/meals*` の全経路・写真の受け取りと保存・後から足した品・写真の解析とカロリーの推定 (起動時の積み直しも) (`meals/`)、写真に書かれた日時と位置の読み取り (`photo_meta/`)。日記が使う「その日の食事」(`listMealsForDate`) は C4、Discord からの登録は E5 で移す |
| C7 天気と判断ルール | **済**: 成長型の判断 (`blackbox/`。条件・ルール・判断の記録・育ち方・`/api/blackbox/*`)、天気のカードと取ってあった予報・いくつもの予報の突き合わせ・行きそうな場所・雨のまとめ・相手の設定 (`weather/`、`/api/weather/*` の全部)、雨の知らせ (起動の 15 秒後と 30 分ごと)、朝の雨のまとめ (毎分見て、設定した時の 0 分に 1 回)。ブリーフィング (C8) の天気の節は `weather/forecast.hpp`・`snapshots.hpp` を使う |
| C8 ブリーフィング・運行情報・帰宅と出発 | **済**: 定期ブリーフィングの節 7 つ (鉄道・天気 2 つ・空気質・ニュース・タスク・防災)・Hora への送信・起動の 50 秒後から毎分見る予定・`/api/briefing/{preview,test}` (`briefing/`)、関東の運行情報の控え (起動時と 5 分ごと) と `/api/rail-status/kanto` (`rail_status/`)、帰宅と出発の判定 (起動の 20 秒後と 1 分ごと)・LINE への知らせ・`/api/home-presence*`・Discord の古い位置のきっかけの移し替え (`home_presence/`)。Discord へは E5 の Bot (`App::briefing_to_discord`・`App::home_notice_deps`) が送る。この 3 つの領域には、Alexa の読み上げも Legatus の経路も無かったので、落としたものは無い |
| C9 AI ハブ | **済**: `/api/ai/*` の全経路・昨日の記事と今日の助言を決めた時刻 (既定は 6 時) に作る仕事 (`ai_hub/`)、記事を Tabula へ写す口 (`tabula/article_document`)、外へ出す前の検査 (`outbound_check/`) と、記事の全部を調べる `memoria-server check-ai-notes [--db <memoria.db>] [--json]` (Node 版の `npm run ai-notes:check-notion-transfer`) |
| C10 RSS | **済**: `/api/rss/*` の全部・フィードの取得と解析・採点と要約とまとめ・30 分ごとの取り直し (`rss/`)、崩れた XML の読み取り (`xml/`)。Node 版は条件つきの取得 (ETag など) をしていないので、C++ 版もしていない。`/api/rss/discord-post` は E5 の Bot が投稿する |
| D1 タスク | **済**: `/api/tasks*` を Actio へ取り次ぐ口・目標の記録 (`/api/goal-evals` と毎朝 7 時の記録)・毎朝のタスクの知らせ (`tasks/`・`goals/`)、作業の委託 (`/api/agent-projects*`・`/api/agent-runs*`・`/api/tasks/:id/agent-run`、`agents/`)、ほかのサービスからの知らせの受け口 (`/api/notifications`、`notifications/`)、会話の控え (`/api/external-chat/messages`、`external_chat/`)。Concordia への委託 (`llm.task_runner` を `delegation` にし、[サービス間の接続](../interface/service-link.md)を開いたときだけ。Node 版には無い) も。残りは、Windows で本物の CLI を任せて動かすこと (本社PC)。タスクの整理・確認と、手元の表に置く古い動きは移さない |
| D2 本 | **済**: `/api/books*` の全経路・本棚・書誌探し (Google Books・国会図書館・openBD・LLM)・空いた書誌を埋める・新刊・薦める本・読んだ本の取り込み・週に 1 度の見直し (`books/`)。Discord のコマンドと知らせの文は `books/chat` (E5) |
| D3 買い物 | **済**: `/api/shopping/*` の全経路 (設定・毎日の一覧・いちばん安い品の検索)・ページからの品の拾い方・毎日の一覧作り (`shopping/`)。Memoria の中に残す (計画書の 7 章) |
| D4 支出 | **済**: `/api/spending-logs*` の全経路 (Quaestor からの取り込み・一覧と日ごとのまとめ・GPS との突き合わせ・傾向の集計・手元の LLM の助言と本人の同意) (`spending_log/`)。定期の処理は、Node 版にも無い。中身 (金額・店・品名) はログに出さない |
| D5 リリース監視・開発量・コード量 | **済**: `/api/release-watch/*` の全経路・相手ごとの版の取り方 (GitHub・RSS / Atom・ページ)・要約・毎日の巡回 (起動の 40 秒後から毎分見る) (`release_watch/`)、`/api/dev-throughput*`・Revisor と GitHub から集める仕事 (起動時と 1 時間ごと) (`dev_throughput/`)、コード量の集計 `memoria-server code-volume …` (Node 版の `npm run code-volume`。`code_volume/`)。残りは、`gh auth token` を呼ぶ所を Windows の実機で確かめること |
| D6 LLM の使用量 | **済**: `/api/llm-usage*` の全経路 (`llm_usage/`)。Claude Code と Codex の記録の読み取り (押したときだけ、裏の 1 本で動く。定期の処理は Node 版にも無い)、値段の表と計算し直し、プロジェクトの見分け、集計、手元の道具の数、Concordia から読む契約の残量。値段を変えるときは `price.cpp` の表と `kPriceVersion` を一緒に変える (前の版で出した行は、次の読み取りで計算し直される)。Windows の実機では未確認 |
| D7 全体検索 | **済**: `/api/clever-search`・控えの一覧と 1 件 (`clever_search/`)。手元の記録は A1 の写しと全文検索の索引、タスクは Actio から読む (`tasks_`)。同じ言葉の 2 度目は控えを返し、Actio へも聞かない |
| D8 Tabula・性格・Tendentia | **済**: Tabula の編集画面の中継 (`/tabula/*`)・文書を読む口 (`/api/tabula*`)・会話と Notion と Markdown の取り込み (`/api/notes/*`)・保存したページの読み直し (`/api/bookmarks/:id/reparse`) (`tabula/`)、性格の傾向を Voluptas へ渡す口 (`personality/`)、Tendentia の要点 (`tendentia/`) |
| E1 MQTT | **済**: 内蔵の broker (端末の OwnTracks が直接つなぐ。`mqtt/broker`・`session`・`packets`) と、よその broker の購読 (`MEMORIA_MQTT_URL` があるとき。`mqtt/subscriber`)。どちらも `locations::Inbox::accept` へ渡す。topic と本文の読み方は `memoria-owntracks` と同じもの (`native/owntracks/message/`) を使う |
| E2 WebPush と LINE | **済**: 鍵 (`vapid.json`)・送信・届かなくなった購読の停止・`/api/push/{vapid-public-key,test}` (`push/`)、知らせ 4 つ (要約が 5 件か 5 分溜まるごと・ディグ・日記・RSS)、LINE の設定と試し送り (`/api/line/{settings,test}`。`line/`)、Concordia が中継する LINE の会話 (`/api/integrations/line/webhook`・`/api/line/relay*`。`line_relay/`)。残りは、LINE からのタスクの登録と「きょうのタスク」→ D1 (`App::line_relay_actions` の 2 つを入れ替える。いまは Actio につながらないときと同じ返事)、`/api/notifications` → D1 (`push_.send_to_all`)、天気の知らせ → C7・C8 (`notifier()`) |
| E4 Discord の接続 | **済**: Gateway のやりとり (`discord/gateway_protocol`)・つなぎ直し (`gateway`)・REST と送りすぎの制限 (`rest`・`messenger`)・見えているチャンネルの控え (`channel_book`)・出来事を順に渡す所 (`event_desk`)・起動と停止 (`bot`・`live_bot`)。残りは、本物の Discord につないで確かめること (本番の切り替えのとき。同じ token で Node 版と同時には動かさない) |
| E5 Discord の働き | **済**: チャンネルの用意・活動の記録・発言からの登録 (タスク・メモ・しおり・食事)・返信とリアクションとボタンで済みにする・スラッシュコマンド 8 つ・本の★のボタン・状態のカード・決まった時刻の投稿 (ニュース・日記の要約・おすすめ)・新刊と取り込みの催促・ブリーフィング・帰宅と出発の知らせ・`/api/discord/{config,announce,recommend/post-now}`・`/api/rss/discord-post`。移さないのは、タスクの通知 (`discord/notify/{engine,scheduler,daily-review,config}`・`/api/discord/notify-triggers*`・`/task-review`・新しいタスクを #task へ流す働き) |
| E6 通信の記録 | **済**: `/api/packet-monitor/*` の全経路 (`packet_monitor/`): `raw.tsv` のまとめ・内蔵の辞書・登録した宛先・逆引き・AI の見立て・tshark で中身を見る口。Windows のソケットと Sysmon の読み取りは、PowerShell ではなく Win32 (`system_connections.cpp`)。定期の処理は Node 版にも無い。残りは、本社PC でソケット・Sysmon・本物の tshark を動かして確かめること。まとめを出す画面は G8 で作った (`/ui/userapps/packets`) |
| E7 ふるさと納税 | **済**: `/plugins/furusato-nozei/*` の全経路と画面のファイル (`furusato/`)、「ユーザーアプリ」の一覧と傾向 `/api/plugins*` (`user_apps/`)。表の名前と形は Node 版のアプリと同じで、最初に使われたときに作る。画面は G8 で作り直した。前の番地 `/plugins/furusato-nozei/` は `/ui/userapps/furusato` へ移す |
| F1 MCP・フック・台本 | **済**: MCP サーバ・Claude Code と Codex のフック・git の post-commit のフックを、1 つの実行ファイル `memoria-mcp` に (`native/mcp/`)。残りは、呼び方の切り替え (下の「F1 の呼び方の変更」。本番の切り替えと一緒に行う) と、Windows の実機での確認 |
| G1 画面の土台とブックマーク | **済**: 骨組み・部品・CSS・JS (`native/server/src/ui/`・`native/server/ui/assets/`)、ブックマーク・語の窓・ノート (Tabula)・設定の通知。`/ui/` に置く |
| G2 画面: ディグ・辞書・ドメイン・クレバーサーチ・キュー | **済**: `/ui/dig` (3 段の途中経過・テーマ・語の関係の図・結果からの保存・ワードクラウドと親子・合体・自分の語で掘る)、`/ui/database/dict`、`/ui/database/domain`、`/ui/clever-search`、`/ui/queue` (`ui/{dig,dictionary,domains,clever_search,queue}/`) |
| G3 日記・傾向・目標 | **済**: 月の暦と週報の一覧・1 日の日記と材料・メモ・生成と直しの依頼・外部節・さかのぼりの AI ノート (`ui/diary/`)、期間ごとの傾向 (`ui/trends/`)、公開の目標・ロードマップ・Actio の目標 (`ui/goals/`) |
| G4 軌跡・食事・地図 | **済**: ログ > 軌跡 (`ui/tracks/`)、食事 (`ui/meals/`)、場所を直す欄と地図の共通の部品 (`ui/maps/`・`maps.js`・`place-picker.js`)。残りは、本物の鍵で Google の地図を出して確かめること (本社PC。作った環境では、偽の `google.maps` で動きだけを見た) |
| G5 場所・アプリ・宛先・天気・リポ・交通・タスク | **済**: `database/{workplace,apps,endpoints,weather,projects}`・`transit/{search,rides}`・`tasks` (`native/server/src/ui/{workplace,apps,endpoints,weather,projects,transit,tasks}/`)。タスクは Actio への取り次ぎ (`/api/tasks*`) だけを使う |
| G6 ログ・LLM・本 | **済**: ログの残り 14 個 (`ui/worklog/`。支出は `ui/spending/`、開発量は `ui/dev_throughput/`)、使用量と契約の残り (`ui/llm_usage/`)、本 (`ui/books/`)、作業場所の地図の欄 |
| G7 AI・ニュース・買い物 | **済**: `/ui/ai/{recommend,articles,seeds,advice,releases,trends}` (`ui/ai/`)、`/ui/rss` と中の 6 つ (`ui/rss/`。中の切り替えは画面が自分で出す)、`/ui/shopping` (`ui/shopping/`) |
| G8 設定・はじめての案内・ユーザーアプリ | **済**: 設定の残り 7 個 (`ui/settings/`)、はじめての案内 6 枚 (`ui/tutorial/`。初めての端末では `first-visit.js` が誘う)、通信の記録 (`ui/packets/`。新しく作った)、ふるさと納税 (`ui/gifts/`)。残りは、本社PC で通信の記録のプロセスごとの画面 (Windows だけ中身が入る) と本物の tshark を見ること |
| G9 `/` の切り替えとブラウザでの確かめ | **済**: `/` は `/ui/` の画面へ移し、`server/public/` は配らない (`ui/{entry_screens,old_addresses,site_files}`)。前の画面の番地 (`/?tab=…`・`/share` の戻り先) は、当たる画面を開く。全部の画面を本物の Chrome で開く `native/parity/browser.mjs` と、CI の `browser` の job (作った環境に Chrome が無かったので、本物での確かめは CI だけ)。残りは、できた画像 (artifact の `screens`) を人の目で見ること、ホーム画面に置いた PWA と本物の通知を押したときの動きを、本番の切り替えのときに実機で見ること |
| H1 デスクトップ版 | **済**: `memoria-desktop` (`native/desktop/`。Windows だけ)。窓・常駐の印・自動起動・本体の起動と停止・`window.memoria`。作り方と確かめ方は [README](../../native/desktop/README.md)。CI の Windows の job で、組み立てと `memoria_desktop_smoke` (本物の WebView2 で画面を開く) が通る。残りは、本社PC で窓・印・自動起動・ログオフを見ること。配る形 (インストーラー) はまだ無い |
| 残り | 移植の段 (A0〜H1・S1) は全部 main にある。残りは、本社PC での確認 (各段の「残りは」)、本番の切り替え、そのあとの Node 版の削除。どれも K.M. の返事をもらってから |

## 決まり

- 1 段 = 1 PR。CI が全部緑なら main に入れる (K.M. 2026-12-24「PRはCi通ったならマージして良い」「mainマージは全て許可する」)。
  本番の切り替え・本社PCの操作・本番データの移行・Node 版の削除は、別に K.M. の返事をもらう
- Node 版の動きを正解にする。わざと変えた所は下の「Node 版との差」に書く
- 公開リポなので、秘密・個人の情報・直していない弱点の説明は書かない

## 手元で回す

```sh
git submodule update --init lib/portus lib/lapilli lib/lorica lib/celeritas
sudo apt-get install -y ninja-build libssl-dev mosquitto mosquitto-clients
cmake -S native -B native/build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DMEMORIA_NATIVE_WARNINGS_AS_ERRORS=ON
cmake --build native/build && ctest --test-dir native/build --output-on-failure
```

Node 版を手元で動かすには `server/` で `npm ci` する。`@ludiars/blackbox` は GitHub Packages の認証が要る。
認証が無い所では、その 1 つだけを外して入れ、`lib/lapilli/packages/blackbox` のソースを
`node_modules/@ludiars/blackbox` へ束ねて置けば動く (手元の確認だけに使い、コミットしない)。

## 段の進め方 (A2 から先)

1. `native/server/src/<領域>/` に、DB の読み書き (`store`)・処理・経路 (`routes`) を分けて書く。DB は `db::SharedDatabase::with()` の中だけで触り、
   鍵を持ったまま通信や LLM を待たない
2. `app.cpp` の表へ、Node 版の登録の順に足す
3. `native/parity/cases/<領域>.mjs` に、始めの行 (`seed`) と送る要求を書く。応答と、終わりの DB の全部の行が比べられる
   (`node native/parity/http.mjs --native native/build/server/memoria-server <領域>`)
4. わざと変えた応答は、その要求に `intended` を付けて Node 版の側を直してから比べ、下の「Node 版との差」にも書く
5. 外のページを取りに行くものは、偽の Web サーバ (`lib/outside.mjs`) で比べる。私設アドレスは本体が断るので、文書用の公開アドレスを端末に足しておく:
   `sudo ip addr add 198.51.100.7/32 dev lo` (無ければ、断られるものだけを比べて「note」を出す)
6. LLM に頼む文や、外の CLI・API に届くものは、`native/parity/llm-cases.mjs` に足して `llm.mjs` で比べる
   (`cmake --build native/build --target memoria-parity-probe`、`node native/parity/llm.mjs --probe native/build/parity/probe/memoria-parity-probe`)
   本文の取り出しは `html-samples.mjs` (書いた HTML と、部品を並べ替えて作った 3,000 個)、待ち行列から動く辞書は `catalog-cases.mjs`。
   偽の LLM の返事は、偽のページや窓の題名に `replyMark(返事)` を書いて決める (`lib/fake-llm-api.mjs`)

## 画面を 1 タブ作る (G2〜G8)

割り振りは [cpp-port.md](cpp-port.md) の 5.0。C++ が HTML を返す。React・TypeScript・新しい第三者の JS は使わない。
前の画面を写すのではなく、`server/public/` を読んで「何を見せて、何を押せるか」を拾い、下の形に作り直す。**手本は `native/server/src/ui/bookmarks/`** (一覧・詳細・フォーム・ファイル)、
短いものは `ui/settings/notice_screens.cpp`。

### 足すファイル

1. `native/server/src/ui/<タブ>/screens.{hpp,cpp}`: 経路。`void add_<タブ>_screens(Screens&)` の中で `show` (GET) と `act` (POST) を足す
2. `native/server/src/ui/<タブ>/*_view.{hpp,cpp}`: 見た目。1 ファイル 1 つのまとまり (一覧・詳細・グラフ)、300 行まで
3. 要れば `native/server/ui/assets/<タブ>.css` と `<タブ>.js`
4. 1 行ずつ足す所。どれも**自分の段の見出し (`//G3` や `#G3`) の下**に書く (合わせるときに衝突しない)
   - `native/server/CMakeLists.txt` の `#画面` の並び (cpp) と `memoria_ui_assets` (css・js)
   - `native/server/src/ui/routes.cpp` の `add_<タブ>_screens(screens);` と、上の `#include`
5. `native/parity/cases/ui-<タブ>.mjs` (同じ操作で DB が同じこと) と `native/parity/shots/<タブ>.mjs` (ブラウザで開く画面の材料)

タブの名前と番地 (`/ui/<タブ>/<中のタブ>`) は `ui/tab_list.cpp` に全部入れてある。まだ作っていないものは「前の画面で開く」の案内が出て、`show` を足せばそちらに替わる。

### 書き方

```cpp
Reply show(Visit& visit) {
	const Json page = visit.get(address("/api/things", { { "q", visit.query("q") } }));	//断られたら、理由の画面に自動でなる
	Html rows;
	for (const Json& item : page.at("items").items()) rows += html(R"(<li id="thing-{}">{}</li>)", plain(item.at("id")), item.at("name").as_string());
	return visit.show({ .tab = "dig", .body = html(R"(<ul id="things" class="rows">{}</ul>)", rows), .styles = { "dig.css" } });
}
Reply save(Visit& visit) {
	visit.send("PATCH", "/api/things/" + path_part(visit.variable("id")), Json::object({ { "name", visit.form().trimmed("name") } }));
	return visit.back("/ui/dig", "保存しました");	//押したときの画面へ戻り、下にひと言を出す
}
```

- **読み書きは `visit.get`・`find`・`send` だけ。** API と同じ関数を、このプロセスの中で直に呼ぶ (DB や領域の関数を画面から触らない)。前の画面が送っていた本文と同じ形を渡す。
  API が断れば、その理由と状態コードの画面になる。まだ移していない経路 (E5〜E7) を呼ぶと 500 になる
- **値は全部 `html()` の `{}` に入れる。** エスケープは勝手に掛かる。文字列をそのまま HTML にする道は無い。`ui/markup.hpp` を読み込む (`portus/markup.hpp` を直に読まない)
  - JSON の数は `plain(値)` か `grouped`・`fixed` を通す (直に渡すと `3.000000` になる)。時刻は `date_time`・`clock`・`calendar_day` (`ui/format.hpp`)
  - `href="{}"` のように番地の全体を入れるのは `Link(文字列)`。途中に入れるのは `/` で始まる番地の続きだけ (`"/ui/dig/{}"`)
  - ひな形の中に `)"`・`{`・`}`・本文の `>` は書けない。style 属性に値は入れられない。大きさや色はクラスで分け、棒は `<progress>` か `chart.hpp`
  - 長いひな形 (4 KB より上) は分ける (コンパイル時に読むので、MSVC の上限に当たる)
- **外から来た URL は `outside_link`・`outside_image`・`web_link` (`ui/links.hpp`) だけを通す。** http と https のほかはリンクにならない。`Link` に直に入れない (同じサイトの中のパスも通るため)
- Markdown と LLM の文は `markdown()` (`ui/markdown.hpp`)。よその HTML を見せるときは、`sandbox` の付いた CSP の応答にして `<iframe>` で出す (`ui/notes/screens.cpp`)
- **インラインの script・style・`onclick` は動かない** (CSP で止めている)。よそのサイトの JS も読めない。Google の地図の画面だけ `Page::outside = Outside::google_maps`
- **消す操作には必ず確かめを付ける。** `action_button` の `.question` か、フォームに `confirm_field(文)`。JS が動かなくても、確かめの画面が出る
- GET は何も書き換えない。書き換えは `act` (POST) だけ
- フォームの欄は `visit.form()`。改行は LF に直してある。`text`・`trimmed`・`number`・`has` (チェック)・`all` (同じ名前)・`file`。
  空の欄を null で送るなら `text_or_null`・`number_or_null`。前の画面が空文字列と null のどちらを送っていたかを、必ず確かめる
- ファイルを受けるときは、`act` の 3 つ目に上限を書く (書かなければ 1 MiB)。API もファイル付きの本文を受けるなら、`visit.forward("POST", 番地)` で届いた本文をそのまま渡す
- 時刻の欄 (`datetime-local`) の値は `input_time(UTC の時刻)`。送られてきた文字は、そのまま API に渡せばこの PC の時間帯で読まれる
- ヘルプは `Page::help` に、前の画面の `page-help.ts` の文を入れる

### 部品

| 部品 | 使い道 |
|---|---|
| `ui/parts.hpp` | ボタン 1 つのフォーム (`action_button`。返事に時間の掛かるものは `.waiting` に待つ間の文字)、選ぶ欄 (`choices`)、印 (`badge`)、何も無いとき (`empty_note`)、右の枠 (`detail_panel`)、浮かぶ窓 (`popup_box`)、ページ送り (`more_bar`)、日付の送り (`day_bar`) |
| `ui/worklog/log_page.hpp` | ログの画面の共通の形: 日付の送りとその日のまとめ (`show_day`)、見ている日 (`asked_date`)。`?date=` は、中のタブを移っても引き継ぐ (`ui/frame.cpp`) |
| `ui/assets/page-errors.js` | どの画面でも読み込む。サーバに届かなかった要求と JS の失敗を、ブラウザのタブを閉じるまで覚え、「ログ > エラー」に出す |
| `ui/words/word_list.hpp` | ワードクラウドの語。押すと「ディグる・辞書に登録・今後出さない」の窓が開く。「ディグる」は `/ui/dig?word=<語>&source=<元の題>` を開き、下書きが入る |
| `ui/record_address.hpp` | 記録の種類と番号 (`bookmark`・`dig`・`cloud`・`dictionary`) から、それを開く画面の番地 |
| `ui/page_slice.hpp` | API が全部を返す一覧を、画面で少しずつ出す (`slice_of`・`offset_of`)。続きは `more_bar` |
| `ui/refusal_words.hpp` | API が英語で断ったわけを、画面の言葉にして送る (`send_in_words`)。載せていないわけは、そのまま出る |
| `ui/source_settings/source_config.hpp` | 見に行く相手を並べた設定 (更新の監視・買い物) の 1 つを直す・足す・外す。API の `issues` を、相手の名前と欄の言い方にして断る |
| `ui/format.hpp` の `ago` | 「3時間前」 |
| `ui/dictionary/entry_search.hpp` | 辞書に、もうその語があるか |
| `ui/address.hpp` | 空でない値だけのクエリ (`address`)、クエリの 1 つの置き換え (`with_query`) と外し (`without_query`。開いているものを消したあとは、`open` を外して戻る)、番地の区切りに入れる値 (`path_part`) |
| `ui/chart.hpp` | 横棒 (`bar_list`。`Bar::link` を入れると、名前がリンクになる) と折れ線 (`line_chart`)。JS は要らない |
| `ui/bar_charts.hpp` | 縦棒 (`column_chart`。2 本まで、高さは 1 本ごと) と、積み上げの横棒 (`stacked_bars`)。`Page::styles` に `bar-charts.css` を足す |
| `ui/assets/parts.css` | `panel`・`toolbar`・`actions`・`cards`/`card`・`rows`・`with-side`/`side`・`facts`・`halves` (2 つ並べる)・`wide-table` と `numbers` (数の表)・`badge`・`muted`。色は `base.css` の変数だけで書く (暗い画面のため) |
| `ui/settings/setting_fields.hpp` | 設定の形の枠 (`setting_form`)、チェック・文字・数の欄、値を出さない鍵の欄 (`secret_field`)、1 度だけ見せる鍵 (`shown_once`)。`Page::styles` に `settings.css` を足す |
| `ui/settings/maps_key_form.hpp`・`notice_screens.hpp` | 地図の鍵を入れる枠、この端末の通知を入れるボタン (どの画面に置いても、押したあと元の画面へ戻る) |

### 部分の差し替えと JS

書くのは属性だけで、ふつうは JS を書かない。サーバはいつも画面の全部を返し、`ui.js` が同じ id の所だけを差し替える。

| 属性 | 働き |
|---|---|
| `data-part="a b"` (リンク・フォーム) | 返ってきた画面の `#a` と `#b` だけを差し替える。POST は、書かなければ `screen detail`。返ってきた画面に無ければ消え、`a?` と書けば残る |
| `data-append="cards"` | 続きを `#cards` の後ろへ足す (`more_bar` が付ける) |
| `data-auto` (GET のフォーム) | 欄を変えたらすぐ送る。検索・並び順・日付 |
| `data-refresh="4"` | 4 秒ごとに取り直す。裏の仕事を待つ所に、待っている間だけ付ける。書きかけの欄のある所には付けず、小さく分ける。`data-from` で、軽い番地から取る |
| `data-chain="<chain>/<call>"` | `data-refresh` と一緒に付ける、裏の仕事の番号 (`ui/following.hpp` の `follow`)。続きを WebSocket で受けている間は秒数を待たず、進んだときだけ取り直す ([chain.md](../interface/chain.md#chainrunning)) |
| (何も書かない) | フォームの `POST` と `data-load` は、1 秒で終わらなければ `ui.js` が後から答えを受け取る (`ui/late_answers.hpp`)。画面の処理は、待つことを考えずに書いてよい |
| `data-load="/ui/…"` | 開いたあとに取りに行く。相手の返事に時間の掛かる所 (Tabula・Actio・地図のデータ) |
| `data-while="保存中…"` (ボタン) | 送っている間の文字 |
| `data-picked="ids"` | 選んだ数が 1 つでもある間だけ出す |
| `data-plain` (フォーム) | 差し替えずに送る (ファイルの書き出し) |

地図・力学配置・`/ws/locations` のように、どうしても要る所だけ `<タブ>.js` を書く: `import { enhance, notify } from './ui.js'` と `enhance('.track-map', (element) => { … })`。
差し替えで入れ替わった要素にも、もう一度呼ばれる。現在地を使うものの手本は `workplace.js` (`<form data-position>` は、送る前に緯度と経度の欄を入れる)。値は `data-…` の属性に JSON (`dump()`) で入れるか、大きければ `/api/…` を直に `fetch` する (読むだけ。書き換えはフォームで)。

### 地図と場所の欄

Google の地図と現在地は、必ず下の部品を通す (地図を作る回数が Google の料金の対象になるので、1 枚を使い回す)。画面の `Page` に 3 つ書く:
`.styles = { "maps.css" }`、`.scripts = { "place-picker.js" }`、`.outside = maps_outside(visit)` (鍵があるときだけ、その画面の CSP を Google へ広げる)。

- **場所を直す欄:** フォームの中に `place_fields({ .lat = plain(…), .lon = plain(…), .lat_name = "latitude", .lon_name = "longitude", .place_name = "name", .has_map = has_maps_key(visit) })` (`ui/maps/place_fields.hpp`)。
  緯度と経度の欄・現在地・クリア・地図で選ぶ・名前で探す・近くの施設名が付く。JS は書かなくてよい。店や施設を選ぶと、`place_name` に書いた欄へ名前が入る
  (textarea なら先頭に書き足し、ほかは置き換え)。住所なども要るときは、`place-picked` (`detail` は `lat`・`lng`・`name`・`placeId`) をフォームで受ける。
  「現在地」を押したときは `position-found` (`lat`・`lng`) も起きる (作業場所は、これで住所を調べる)
- **見るだけのリンク:** `maps_link(緯度, 経度, 文字)`。鍵は要らない
- **自分の JS で地図を描く:** `import { loadMaps, placeMap, currentPosition, knownPosition } from './maps.js'`。`await loadMaps()` は、鍵が無ければ null、読み込めなければわけを投げる。
  `placeMap('名前', 箱, { center: { lat, lng }, zoom })` は、同じ名前の地図を箱へ移して返す (`isNew` のときだけ、押したときの処理を付ける)。
  `currentPosition()` は、ボタンを押したときだけ呼ぶ (ブラウザが許可を聞く)。黙って取りたいときは `knownPosition()` (もう許可があるときだけ)
- 日付を変えても地図を残すには、地図を差し替える場所の外に置き、`day_bar(path, date, "差し替える id …")` にする (`ui/tracks/` が手本)
- 確かめるときも、本物の Google へはつながない。`parity/lib/fake-google.mjs` を置いて `ui-script.mjs` で動かす (`lib/map-checks.mjs`)

### 確かめ方

```sh
node native/parity/http.mjs --native <build>/server/memoria-server ui-<タブ>
MEMORIA_JSDOM=<jsdom を入れた所> node native/parity/ui-script.mjs --native <build>/server/memoria-server
node native/parity/browser.mjs --native <build>/server/memoria-server --out <画像の置き場> <組>
```

- `ui-<タブ>.mjs` の 1 つの要求は、Node 版に送る API (`method`・`path`・`body`) と、C++ 版に送るフォーム (`screen: { path, form, shows }`) の組。本文は**前の画面の TS が送っていたもの**を書く。
  終わりの DB の全部の行が同じなら通る。`fixRow` と、要求を短く書く `open`・`both` は `lib/screens.mjs` のものを使う。`path` を書かなければ、画面を開いて `shows`・`hides` を見るだけ
- 種には `<script>`・`&`・引用符・`javascript:` の URL・空の値・長い一覧を混ぜる
- 全部のフォームについて、うまくいく場合と断られる場合を 1 つずつ
- `ui-script.mjs` は `ui.js` そのものを確かめる。タブの JS を書いたら、ここに足す。`open(番地, prepare)` と書くと、その画面の JS も読み込む順に動く
  (`prepare(window)` で、jsdom に無いものや偽の相手を先に置く)
- `browser.mjs` は、PC に入っている Chrome (PATH か `MEMORIA_CHROME`) を CDP で直に動かす。CI の `browser` の job がいつも全部を流し、画像を artifact `screens` に残す。
  組は `shots/<名前>.mjs` (始めの行 `seed`・始めに開く番地 `pages`・相手の代わり `setup`)、`empty` (何も入っていない DB で全部のタブ)、`checks` (動き。`lib/browser-checks.mjs`)。
  始めの番地の下の画面は、リンクをたどって勝手に見つける。リンクの無い画面 (JS だけが開く窓など) は `pages` に書く
- PC とスマホの幅で開き、CSP に止められたもの・JS の例外・`console.error`・読み込めないファイル・横のはみ出しがあれば FAIL。外への要求はブラウザの側で止める。
  道具だけの確かめは `node --test native/parity/browser-tool.test.mjs` (Chrome は要らない)
- Service Worker・本物の Origin・窓での確かめ・JS を切ったときの動きのように、ブラウザでしか分からないものは `lib/browser-checks.mjs` に足す

## 共通の部品

| 部品 | 使い道 |
|---|---|
| `db/json_row.hpp` | 行をそのまま JSON にする (`select_all` / `select_one`)、値の束縛 (`execute`)。数は double で渡す (better-sqlite3 と同じ) |
| `http/request.hpp`・`http/reply.hpp` | 本文・経路の変数・クエリの読み方と、Hono と同じ形の応答 |
| `js/coerce.hpp`・`js/text.hpp`・`js/local_time.hpp` | `String(x)`・`Number(x)`・真偽・`slice`・この PC の時間帯の日付 |
| `settings/store.hpp`・`settings/privacy.hpp` | `app_settings` の読み書きと、機能の入り切り (`feature_enabled`) |
| `settings/ingest_key.hpp` | 端末や別サービスからの受け口の鍵 |
| `http/same_machine.hpp` | 要求がどこから来たか。`is_known_source` (全部の経路に掛かる)・`is_same_machine`・`is_direct_loopback`・`extension_origin` |
| `http/scoped_access.hpp` | `require_scope(Scope::admin, env, { 経路… })`。Node 版の `requireScope` と同じ条件を、渡した経路の全部に掛ける |
| `llm/runner.hpp` | `App` の `llm_` を `llm::Runner&` で受け取り、`run({ .task = llm::Task::dig, .prompt = …, .tools = {} })`。返事が来るまで戻らないので、待ち行列の仕事かハンドラから、**DB の鍵を離して**呼ぶ。`.tools` は、無指定 = CLI の既定、空の並び = 使わせない |
| `jobs/queues.hpp` | `queues_.dig.enqueue(見出しの JSON, 仕事)`。見出しは画面に出るので Node 版と同じキーにする。終わりを待つなら戻り値の `wait()` |
| `jobs/requests.hpp` | 別の領域の仕事を頼む口 (`requests_.summary(id)` など)。全部が本物の関数になった (`app.cpp` が入れる)。起動時の積み直しは `App::resume_jobs` に Node 版の順で足す |
| `chains/routes.hpp`・`chains/work.hpp` | 長い仕事の進み具合を画面へ返す。今の口を `chains::with_chain` で包み、仕事を `Work::run` の中で `Step` に分けて書く。今の口や時計からの仕事は `Ledger::open` で載せる。決まりは `spec/interface/chain.md`、手本は `tests/chains_test.cpp` |
| `chains/side_by_side.hpp` | 同じ形の仕事を、決めた本数の糸で並べて進める (記事を書く、束ごとの保存と分類)。本数を 1 にすれば、呼んだ糸で順に進む |
| `chains/number_text.hpp` | チェーンの封筒は小数を運べないので、`rating` や `score` を文字列にして載せる |
| `chains::Step::run_unseen` | 段に分けて書いた仕事を、段を見せずに動かす (まとめ直しの 1 件ずつ) |
| `jobs/queue_turn.hpp` | 列の順番だけを取っておき、待つ間にできることを先に進める仕事 (ディグ、ワードクラウド) |
| `runtime/stop.hpp` | 本体が終わるときの印。`llm::Runner` は自分で見る。自分で通信や子プロセスを待つ仕事は `portus::FetchRequest::cancel`・`lapilli::process::run` に渡し、打ち切られたら `runtime::Stopped` を投げる。**`Stopped` は `std::exception` ではないので、失敗として DB に書かれず、次の起動で入れ直せる** (`catch (...)` で捕まえない) |
| `runtime/periodic_task.hpp` | 決まった間隔で動く仕事 (`setInterval`) と、遅らせて 1 回だけの仕事 (`setTimeout`。`interval` を省く)。失敗はログに残して次の回へ進む。`schedule` で入れ直し、`pause` で休み、`stop` で終わりを待つ。1 つの仕事は重ねて動かない。予定を入れるのは `App::start_periodic_tasks` (待ち受けを始めた後)、止めるのは `App::stop` (停止の印を立てた後) |
| `runtime/wait.hpp` | 相手を叩き続けないための間。停止の印が立てば `Stopped` |
| `llm/run_cli.hpp`・`lapilli/process.hpp` | CLI を 1 回起こす / そのほかのコマンド (`netsh`・`tshark` など) を起こす。どちらもシェルを通さず、時間切れでは孫まで止める |
| `net/public_fetch.hpp` | 利用者や外から来た URL の文字列を取る。私設アドレスを断り、転送のたびに調べ直す。大きさ・時間・停止の印。**外の URL は必ずここか、次の 1 往復の部品を通す** (Portus の `fetch` は名前を引き直すので、決まった相手にだけ使う) |
| `net/public_hop.hpp` | 上の 1 往復だけ。見出しや 304 を自分で見る RSS・買い物が使う |
| `net/browser_page.hpp` | ブラウザを名乗ってページを 1 つ取る (状態・見出し・HTML)。大きすぎれば頭だけ、HTML でなければ本文は読まない。停止は `runtime::Stopped` で返る。見出しを自分で見るなら `net::fetch_public` |
| `net/web_url.hpp` | `new URL(…)`。日本語のホスト名も読む |
| `html/document.hpp` | 崩れた HTML の木 (node-html-parser と同じ形) |
| `html/document.hpp` の `find_in`・`find_all`・`is_inside`・`has_class` | CSS のセレクタの代わり (`dig/web_search.cpp` が手本) |
| `html/page_parts.hpp` | 題名・`<meta>` の値・画面に出る文字だけ |
| `llm/reply_json.hpp` | 「JSON だけを返して」と頼んだ返事から、最初の `{` から最後の `}` までを読む |
| `llm/reply_json.hpp` の `parse_fenced`・`js/coerce.hpp` の `property` | 全体を囲む ``` も外して読む。配列に混ざった null を、Node 版と同じ文で失敗にする |
| `js/lower_case.hpp` | `toLowerCase()`。表は `server/tools/generate_tables.mjs` が作る |
| `html/open_graph.hpp`・`html/entities.hpp` | リンクカードの材料、実体参照 (`he.decode`) |
| `charset/decode.hpp` | Shift_JIS などを UTF-8 に。表は `server/tools/generate_tables.mjs` が作る |
| `js/utf8.hpp` | `\s` の判定、`replace(/\s+/g, ' ')` と、その前後も除いたもの |
| `http/request.hpp` の `days_query`・`date_query`・`number_query_or` | 「直近 n 日」・日付・`Number(q) || 既定` のクエリ |
| `js/local_time.hpp` | この PC の時間帯の日付、日付のずらし (`setDate`)、DB の 2 つの形の時刻を読む `parse_utc` |
| `db/day_window.hpp`・`db/parsed_column.hpp` | `datetime('now', ?)` に渡す「n 日前」、列に入れた JSON を読む |
| `trends/day_series.hpp`・`trends/tally.hpp` | 日ごとの並び、名前ごとの数え上げ (JS の Map と安定な sort と同じ順) |
| `geo/distance.hpp` | 2 点の距離 (haversine)。B5・B6 でも使う |
| `github/api_client.hpp` | GitHub の API への GET (鍵・見出し・同じ相手の中の転送)。宛先は `MEMORIA_GITHUB_API_BASE` で変えられる (見比べの偽の相手のため) |
| `github/user_commits.hpp` | ある人のコミットの一覧 (`fetchGithubRange`)。C5 の週報でも使う |
| `github/day_commits.hpp`・`github/watched_repos.hpp` | 日記に残す 1 日のコミット (`fetchGithubActivity`)、作業一覧の GitHub のリポ (`diaryRepos`) |
| `diary/day_metrics.hpp` | 1 日の集計 (`aggregateDay`)。`Lists::all` は LLM に渡すとき。返すのは JSON なので、そのままファイルに残せる |
| `diary/entries.hpp` | 日記の行の読み書き (`getDiary`・`upsertDiary`)。集計とコミットは `<data>/diary/<日付>.json` に入る。Discord・AI ハブなどの段は `app.cpp` から関数として渡す |
| `diary/calendar.hpp` | 週の範囲と、月の何番目の月曜か (`weekRangeFor`・`weekOfMonth`) |
| `diary/diary_jobs.hpp`・`weekly_jobs.hpp` | 日記と週報を積む。ほかの領域からは `requests_.diary(日付, 指示)`・`requests_.weekly(日付)` で頼む |
| `weather/codes.hpp` | 天気の番号の読み方 (`describeCode`)。天気の段でも使う |
| `weather/forecast.hpp`・`weather/snapshots.hpp` | Open-Meteo の予報 (`fetchForecast`・`isRainingNow`・`nextRainStart`・`summarize`)、取ってあった予報、設定で決めた場所といちばん新しい位置 |
| `blackbox/engine.hpp` | 成長型の判断。`decide(問い, LLM に聞く関数)`。使えるルールがあれば LLM には聞かない。LLM の返事から答えとルールの候補を読むのは `weather/llm_judgement.hpp` が手本 |
| `parity/lib/fake-weather.mjs` | 偽の Open-Meteo・MET Norway・OpenWeatherMap・WeatherAPI。立てない領域では、`servers.mjs` が誰も待っていない所へ向ける |
| `js/parse_float.hpp` | `parseFloat` |
| `parity/lib/day-samples.mjs` | 見比べの種: 1 日の集計が読む表の全部に、日付の境目・時差・壊れた JSON を混ぜた行 (`seedDays`) |
| `parity/http.mjs` の `namedFiles` | 終わりのファイルを、名前も一緒に比べる |
| `activity::record` (`activity/events.hpp`) | 活動の記録を 1 件入れる。日記・タスク・Discord の段は `app.cpp` から関数として渡す |
| `parity/lib/samples.mjs` | 見比べの種: 決まった並びの乱数、「n 日前」、同じ場面を UTC でもう一度 (`inUtc`) |
| `parity/lib/waiting.mjs` | 見比べで、待ち行列が空になるまで待つ要求。JSON が読めなかった理由の文を伏せる |
| `parity/lib/fake-llm-api.mjs` の `ECHO_CLAUDE`・`NO_CLAUDE` | 引数と依頼文をそのまま返す偽の claude、起動できない claude (設定 `llm.bin.claude`。環境変数では変えられず、手元の本物が動いてしまう) |
| `locations/inbox.hpp` | 位置の受け口。`accept(点)` で書いて画面へ流し、`follow(関数)` で足した続きの処理 (場所の名前・乗車・在宅・観測) へ渡す |
| `locations/live_feed.hpp` | `/ws/locations` に繋がっている相手へ流す |
| `wifi/current.hpp`・`net/interfaces.hpp` | この PC の WiFi の名前・有線かどうか、ネットワークの差し込み口の一覧。`wifi::os_commands` は OS のコマンドを起こす口 |
| `net/known_service.hpp` | 決まった相手 (Google の地図・HeartRails など) の API への 1 往復。`service_base(env, 名前, 本物)` で、宛先を環境変数で変えられる。利用者や外から来た URL には使わない |
| `parity/lib/fake-maps.mjs`・`parity/fixtures/maps-shim.mjs` | 偽の Google の地図と HeartRails。両方から同じ要求が届いたかも見る。立てない領域では、`servers.mjs` が誰も待っていない所へ向ける |
| 見比べの `patience`・`watchLive` の `group` | 20 秒より長く待つ要求、裏の処理が流す文を種類ごとに順番を比べる |
| `js/date_parse.hpp` | `Date.parse` (V8 と同じく、フィードの `Fri, 02 Jan 2026 03:04:05 +0900` や `2026/1/2 3:04 PM` も読む。時差の無い日時はこの PC の時間帯) と `toISOString`、時計の表示から UTC への読み直し (`local_wall_to_utc`) |
| `xml/loose_parser.hpp` | 崩れた XML を、Node 版の fast-xml-parser と同じ木にする。更新の監視 (D5) も同じ設定。書誌は CDATA を文に混ぜる設定なので、`Cdata::as_text` を渡す |
| `input_check/checker.hpp` | Node 版の zod で確かめている本文とクエリを、同じ知らせ方 (`issues`) で断る。`books/book_check.cpp`・`shopping/config_check.cpp` が手本 |
| `js/sort_key.hpp` | 日本語の混ざる名前の並び (`localeCompare` の代わり)。大文字と小文字・ひらがなとカタカナ・全角と半角を同じ字とみなす |
| `js/grouped_number.hpp` | 整数の `toLocaleString('ja-JP')` (3 桁ごとの `,`) |
| `user_apps/trends.hpp` | ユーザーアプリの傾向 (`plugin_trends`) への書き込みと一覧。書く側は `app.cpp` から関数として渡す |
| `parity/packet-samples.mjs`・`parity/fixtures/bin/fake-tshark.sh` | PacketMonitor の記録の種と、宛先の名前で振る舞いを選ぶ偽の tshark |
| 見比べの `intendedHeaders` | わざと変えた見出しを、Node 版の側で直してから比べる |
| `llm/fenced_reply.hpp` | 前置きの付いた返事から、最初の ``` の中身と、その中の JSON の配列を読む (`extractJsonArray`)。更新の監視 (D5) でも使える |
| `books/names.hpp`・`parity/book-samples.mjs` | 題名をそろえた鍵・ISBN・日付・著者・シリーズの読み方と、Node 版と比べる文 11,000 個 (`llm.mjs … books`) |
| `rss/text.hpp` | 札と実体参照を外す・切って「…」を付ける・`slice` の片割れを Node 版が書いた行と同じ U+FFFD にする |
| `push/notice.hpp` | 利用者への知らせの形。`app.cpp` の `notifier()` を渡すと、裏の 1 本のスレッドで全部の端末へ送る (待たせず、例外も投げない) |
| `push/sender.hpp` | `send_to_all(payload)`: 端末がそのまま読む JSON を送り終わるまで待ち、`{ sent, revoked, errors }` を返す。`/api/notifications` (D1) のように結果を応答に入れるとき |
| `net/public_hop.hpp` の `post_public_hop` | 外から来た https の URL へ POST を 1 つ (私設アドレスを断る) |
| `line/client.hpp` の `push_text` | 設定してある LINE の送り先へ文を送る。長い文は 5000 字ごとに区切る |
| `diary/memo_line.hpp` | 今日の日記のメモに `HH:MM …` を 1 行足す (`appendDiaryLine`)。タスクの登録の記録 (D1) でも使う |
| `mqtt/session.hpp` | MQTT 3.1.1 の broker の側のやりとり (ソケットを知らない)。位置を受けるだけで、配る働きは無い |
| 見比べの `MEMORIA_MQTT_BROKER: 'on'` | 領域の `env` に書くと、両方の本体に別々の番号の broker を立てる (`watch(ports, servers)` の `servers[i].mqttPort`)。端末の代わりは `lib/mqtt-phone.mjs` |
| 見比べの `notices` | 領域に `export const notices = true;` と書くと、偽の Push サービス (`lib/fake-push.mjs`) が両方から届いた知らせを復号し、署名を確かめて比べる |
| `js::to_number(body.find("x"))` | `Number(body.x)`。項目が無ければ NaN (`body.at("x")` を渡すと 0 になる) |
| `parity/lib/live.mjs`・`parity/lib/fake-commands.mjs` | WebSocket の切り替えと届く文の見比べ (領域の `watch`)、`netsh` のような OS のコマンドの偽物 |
| `portus/http_multipart.hpp` | 写真などの受け取り (multipart)。`meals/upload.cpp` が手本。上限は経路の `with_body_limit` と `MultipartLimits` の両方に書く |
| `photo_meta/photo_meta.hpp` | 写真 (JPEG・PNG・HEIC・AVIF・TIFF) に書かれた撮影日時と位置。見比べの写真は `parity/photo-samples.mjs` (壊したものも含めて約 4,150 枚)、`llm.mjs … photo-meta` だけでも動かせる |
| `parity/lib/fake-llm-api.mjs` の `startFakeApi({ replyTo, mask })` | 依頼文を見て返事を決める相手 (`/custom`)。毎回変わる番地などは `mask` で伏せてから、同じ要求が 2 つずつ届いたかを見る |
| `js/nfkc.hpp` | `normalize('NFKC')`。表は `server/tools/generate_tables.mjs` が作る (全部の文字を `llm.mjs … shopping` で Node と比べている)。禁止語の検査 (`outbound_check/forbidden_terms`) でも使う |
| `js/pattern_case.hpp` | 正規表現の `i` と `u` の付いた比べ方 (`fold_case`) と `[\p{L}\p{N}_]`。表は `server/tools/generate_tables.mjs` が作る |
| `outbound_check/scan_text.hpp` | 文を 1 文字ずつ見て、正規表現と同じ所に当てる道具。見つけた場所は UTF-16 の単位で返す |
| `parity/check-samples.mjs` | 外へ出す前の検査の例。規則 1 つごとに、当たる・当たらない・境目の文を並べた表と、それを並べ替え・壊して作った 6,000 個 (`llm.mjs … outbound-check`) |
| `html/document.hpp` の `structured_text`・`find_all_in` | 画面の改行と段落に合わせて行を分けた文字 (node-html-parser の `structuredText`)、ある要素の中の全部 |
| `parity/page-samples.mjs` | 保存した会話・Notion のページの見本と、部品を並べ替えて作った 3,000 個 (`llm.mjs … saved-pages`) |
| `external_chat::keep_message` | LLM との会話の控えに 1 件足す |
| `tabula/client.hpp` | Tabula に文書を作る (`Client::import`)。同じ中身なら何度送っても 1 つの文書になる |
| `js/nfkc.hpp` | `normalize('NFKC')`。表は `server/tools/generate_tables.mjs` が作る (全部の文字を `llm.mjs … shopping` で Node と比べている)。C9 の秘密を伏せる所と検索でも使う |
| `tasks/actio_tasks.hpp` | タスクを読み書きする、ただ 1 つの口 (`App` の `tasks_`)。`list({ .status, .kind, .limit })`・`unfinished(20)` (「これから」と「進行中」を 20 件ずつ。ブリーフィング・助言・Discord の見せる分)・`find(番号)`。全部を読むなら `.kind = "all", .limit = tasks::kNoLimit` (全体検索・性格の共有)。返すのは Node 版の `TaskRow` と同じキーの行。Actio の返事を待つので **DB の鍵を離して**呼ぶ。届かなければ例外なので、材料の 1 つとして使う所は自分で受けて「無し」にする (Node 版の各領域と同じ)。ほかの領域は include せず、`app.cpp` から関数として受け取る |
| `tasks/journal.hpp` | タスクを作る・直す (日記のメモと活動の記録も残す)。LINE の「タスク」(E2) と Discord (E5) はここを通す |
| `tasks/select.hpp` | 知らせに載せるタスクを選ぶ (`selectTasks`。分類と締切の条件)。LINE の「今日」のほか、帰宅と出発 (C8)・Discord (E5) でも使う |
| `diary/quick_note.hpp` | その日の日記のメモに「HH:MM 本文」を 1 行足す (`appendDiaryLine`)。LINE の「にっき」でも使う |
| `runtime/live_process.hpp` | 長く動くプログラムを起こし、出力を届いた順に受け取る。番号 (pid) も分かる。止めると孫まで止まる。結果をまとめて受け取ればよい仕事は `lapilli/process.hpp` |
| `js::last_units` (`js/text.hpp`) | `slice(-n)` |
| `parity/lib/fake-actio.mjs` | タスクを覚えている偽の Actio。両方の本体に 1 つずつ立てて、届いた要求 (見出しの鍵・本文) を順番も含めて比べる |
| `js/regexp.hpp` | 利用者が設定に書いた正規表現 (`new RegExp(…)`。フラグなし)。読み方と断り方は V8 と同じで、手間が掛かりすぎる組み合わせは失敗にする。自分で書く決まった形には使わない (手書きの走査のほうが速い)。見本は `parity/pattern-samples.mjs` (`llm.mjs … patterns`) |
| `github/cli_token.hpp`・`github/code_files.hpp` | この PC の GitHub の鍵 (`MEMORIA_GH_TOKEN`・`GITHUB_TOKEN`・`gh auth token`)、コードの行数に数えるファイルか |
| `parity/code-volume.mjs` | コード量の集計を、両方のコマンドで動かして比べる (出力・ファイル・届いた要求) |
| 見比べの `ownSettings` | 毎日の巡回 (買い物・更新の監視) は、どの領域でも設定で止めてある。既定のまま動かす領域は、その設定の名前を書く。GitHub の API は、どの領域でも誰も待っていない所へ向け、`gh` は偽物 (`fixtures/gh-bin`) を使わせる |
| 見比べの `setup` が返す `envs` | Node 版と C++ 版に別々の環境変数を渡す。相手が状態を持つときに使う |
| `briefing/delivery.hpp` の `DiscordOutlet` | ブリーフィングの Discord の送り先 (`is_ready`・`post`)。分けた文 (`discord_parts`) を渡すので、前の投稿の書き換え (`briefing-post.ts`) は Discord の段 (E5) が持つ |
| `home_presence/destinations.hpp` | 知らせの送り先 (`shared/notify-sink.ts`)。`Senders` の `line`・`discord` に送る関数を入れる。空なら「未起動」 |
| `rss::list_fetched_within`・`tasks::category_names` | 直近 n 分に取り込んだ記事、タスクに付いた分類 (コンマ区切り) |
| `parity/lib/fake-open-data.mjs` | 偽の鉄道の遅れ・空気質・地震・気象庁・Yahoo! 路線情報・Open-Meteo・Hora。聞かれるたびに、並べておいた次の返事を出す。立てない領域では、`servers.mjs` が誰も待っていない所へ向ける |
| `parity/rail-and-home-samples.mjs` | 運行情報のページ (書いたものと、壊したもの 600 個) と、自宅のまわりを歩いた跡 300 本 (`llm.mjs … rail-and-home`) |
| `parity/shop-samples.mjs` | 店のページの見本と、部品を並べ替えて作った 2,500 個 |
| `bookmarks/bulk_save.hpp` | URL をまとめて保存 (ディグ・履歴からの保存でも使う。`app.cpp` から関数として渡す) |
| `js/shape_check.hpp` | 外から来た JSON の形の確かめ (zod 4 の `safeParse`)。間違いの知らせ (`error.message`) も同じ文になる。`Spot` で道を辿り、`ShapeChecker` に渡す (`spending_log/contract.cpp` が手本)。買い物の設定は、先に書いた `shopping/config_check` のまま |
| `js/pretty_json.hpp`・`js/plain_order.hpp` | `JSON.stringify(x, null, 2)`、日付や通貨の記号の `localeCompare` |

| `parity/mcp.mjs` | MCP サーバとフックを、同じ偽の Memoria を相手に動かして比べる (`memoria-mcp` を渡す。`mcp-server/` で `npm ci` が要る) |
| `discord/bot.hpp` | `App` の `bot_`。`post(チャンネルの種類, 文)`・`announce(文)` で投稿する。つながっていなければ false |
| `recommendations/maker.hpp`・`availability.hpp` | おすすめを作る (今の口、チェーン、Discord の投稿の中) / 作れる設定になっているか |
| `parity/lib/fake-discord.mjs`・`discord-scenario.mjs`・`fixtures/discord-shim.mjs` | 偽の Discord (Gateway と REST)。出来事を流し、届いた要求を場面ごとに比べる。Node 版の discord.js の宛先は shim が差し替える。どの領域でも、`servers.mjs` が誰も待っていない所へ向けてあるので、本物へはつながらない |

## F1 の呼び方の変更 (本番の切り替えのときに行う)

`memoria-mcp` は Memoria の本体とは別に、呼ぶ側が起こす。宛先は、どれも環境変数 `MEMORIA_URL` (既定は `http://localhost:5180`)。

| いま (Node) | 変えた後 | 書き直す所 |
|---|---|---|
| `node <Memoria>/mcp-server/index.js` | `memoria-mcp` (引数なし) | Claude Desktop / Claude Code の MCP の設定の `command` と `args`。`npm start` が読んでいた `.env` は読まないので、`env` に `MEMORIA_URL` を書く |
| `node …/server/hooks/claude-code-prompt.mjs` | `memoria-mcp hook claude-code` | `~/.claude/settings.json` の `UserPromptSubmit` |
| `node …/server/hooks/codex-prompt.mjs` | `memoria-mcp hook codex` | `~/.codex/hooks.json` の `UserPromptSubmit` (codex の側でもう一度 trust する) |
| `~/.memoria-hooks/post-commit` (+ `post-commit.mjs`) | `memoria-mcp hook post-commit` を呼ぶ 1 つのファイル | `memoria-mcp install-git-hook --force` を 1 回 (`--repo <path>`・`--print` も同じ)。前の `post-commit.mjs` は残っていても使われない |
| `npm run code-volume -- …`・`npm run ai-notes:check-notion-transfer -- …` | `memoria-server code-volume …`・`memoria-server check-ai-notes …` | 手で打つ人の覚え書き |

手引きの文 (`/api/config/setup-docs` の MCP の章、`README.md`、`docs/setup/`) も、そのときに直す。

移さない台本:

- `server/scripts/build-server.mjs`・`build-frontend.ts`: Node 版の本体と画面を束ねるためのもの。Node 版と一緒に無くなる
- `server/scripts/migrate-tasks-to-actio.mjs`: 手元のタスクを Actio へ写す 1 回限りの引っ越し。タスクはもう Actio にある (計画書の 7 章)
- `privacy.mcp_autostart_enabled` で MCP サーバを子プロセスとして起こす働き (`server/lib/mcp-server.ts`): 標準入力を閉じて起こすので、
  Node 版でもすぐに終わり、誰も使えない。C++ 版では、設定の項目だけを残して何もしない (MCP の相手が自分で `memoria-mcp` を起こす)

## Node 版との差 (わざと変えたもの)

(`memoria-owntracks` の差は `native/README.md`)

- 接続元を絞る: 全部の経路と `/ws/locations` は、同じ端末・Tailscale・公開用の名前からだけ受ける (`app.cpp` の `admit` で全部に掛かるので、新しい経路に書き足す物は無い)。
  よそのページが起こした要求は、リンクから開くときのほかは断る。拡張機能は、この端末のブラウザから `localhost` へのときだけ通し、応答を読んでよいと答える相手もこれだけにする。
  「同じ端末だけ」の経路 (画面・設定など) は、これまでの条件のまま。使い方ごとの確かめは `parity/cases/known-sources.mjs`、アドレスの条件は `tests/same_machine_test.cpp`。
  使えなくなる呼び方: Tailscale を通さない LAN の端末・コンテナや仮想マシンから別の名前で呼ぶもの・ほかのサービスの画面 (ブラウザ) から直接読むもの。MQTT の受け口も、つないできたアドレスで同じに絞る (この端末と Tailscale。スマホの OwnTracks は `100.` で始まるアドレスへつなぐ)
- HTTP: Node 版では、LLM 使用量の受け口より後ろに登録した全経路 (健康確認と画面のファイルも) が「同じ端末からだけ」の条件を負い、
  `cache-control: no-store` が付く。C++ 版は `http::same_machine_only()` で同じにした。新しい経路を足すときは `app.cpp` の並びを Node 版と揃える
- HTTP: `/` と `/index.html` は `/ui/` の画面へ移す (303)。`/?tab=…` は当たる画面を開く (Node 版の画面は `tab` を読まず、いつも最初の画面)。
  知らせの `url` と `/share` の戻り先は、Node 版と同じ字のまま送る (すでに端末に届いている知らせも、Node 版へ戻したときも開けるように)。
  前の画面のファイル (`/style.css`・`/app.js` など) は 404。`sw.js`・manifest・アイコンは同じ番地・同じ中身で、`native/server/ui/site/` から配る (登録した通知と PWA がそのまま続く)
- HTTP: ファイルは GET と HEAD だけに答える (Node 版は POST などにも返す)。無い `.js` と `.css` への 404 の `cache-control` は、ほかの 404 と同じ `no-store`。
  満たせない Range は 416 (Node 版は 500)
- HTTP: アクセスログは Portus の 1 行 (`access method=… path=… status=…`)。Node 版の `[http] {json}` の形はやめた
- HTTP: 外の相手・子プロセス・LLM の答えを待つ経路 (`waiting_routes.cpp`) は、合わせて同時に 8 件まで。超えた要求には、待たせずに 503 と `retry-after` を返す
  (Node 版は待つ間も 1 本の糸で全部を受ける)。待つ要求で糸が埋まり、死活の確認まで答えられなくなるのを防ぐ。待つ経路を足したら、この一覧にも書く
- HTTP: クエリの数は `http::number_query` で読み、数でなければ 400。`limit` と `offset` は 0 以上の整数だけを通し、`limit` は 10000 で止める
  (Node 版は口ごとに違い、500 になるものと、負の数で全部を返すものがある)。本・横断検索・LLM の使用量・開発の量・Tabula・駅の検索は、自分の決まりで読む
- HTTP: 失敗は、4xx か 5xx と `error` で返す。Node 版が 200 や理由の無い 500 で済ませていた所を直した:
  Discord の投稿ができない (409)、辞書の名前の重なり (409) と空の名前 (400)、同じ ISBN の本 (409)、LINE につながらない (502)、Tabula に写せない (502)
- 拡張機能: 5 つの口 (`app.cpp` の `kExtensionRoutes`) を、ブックマークの鍵 (`x-memoria-bookmark-token`) を付けた、この端末の拡張機能にも開ける。
  拡張の設定の「ブックマーク取込 token」に、サーバーの `MEMORIA_BOOKMARK_TOKEN` と同じものを一度入れる。preflight の答えに `PUT` を足した
- 画面: 公開用の名前で開いて鍵が無いと断られたら、鍵を尋ねて送り直す (`ui.js`)。覚えるのは、そのタブを閉じるまで
- 日記: 1 日分を 1 つの仕事として積む (Node 版は 4 つ)。`queue_depth` と `/api/queue/items` の行も 1 日 1 つになる。段ごとの様子は、チェーン (`spec/interface/chain.md`) で見せる
- ディグ: 下見は、前のディグが終わるのを待たずに始める
- AI アドバイス: Actio に届かなくても、タスクは読めなかったと断って書く (Node 版は 500)
- 週報: GitHub に届かないときも、断り書きを付けて作る (Node 版は `error` で終わる)
- 起動: 前の回が途中で残した行は、積み直すか、失敗として終わらせる。日記・週報・ドメイン・ページ情報・アプリの分類は積み直し (後ろの 3 つは 20 件まで)、
  ディグ・ワードクラウドは `error`、エージェントの実行は `failed` にする (Node 版は、日記とブックマークのほかは「作成中」のまま残る)
- 要約: 失敗しても、前の要約と手で付けた分類を残す (Node 版は消す)。自動で作らない設定なら仕事を積まず、`queued` は `false`、行は「要約なし」のまま済みになる
- まとめて保存 (`/api/visits/bookmark`・`/api/dig/:id/save`): 1 度に 50 件まで。超えたら 400
- ブックマークの検索: `%` と `_` はただの文字。メモも探す
- エージェントの実行: 人が止めたものは `cancelled` で終わる (Node 版は `failed`)
- LINE の中継: 「はい」でタスクを足せたか分からないときは、確認待ちを残して同じ番号のボタンをもう一度出す。同じ番号の 2 回目を Actio は足さないので、重ならない
  (Node 版は確認待ちを先に消すので、やり直しで二重になる)。Actio を待つのは、1 回の受け取り全部で 4 秒まで
- 判断の記録: 1 つの判断への ○× は 1 度だけ数える。済んだものへの逆の判断は 409 (Node 版は、押すたびに数える)
- AI の記事・助言・題材: 返事が空か読めなければ失敗にし、元のネタや前の助言を残す (Node 版は「(本文生成に失敗しました)」の記事を作り、題材なしで終わったことにする)
- 毎朝の仕事: 記事と助言は、失敗したら 10 分おきに 3 回まで。目標の記録は、7 時から 10 分の間、できるまで毎分試す (Node 版は、失敗するとその日は作らない)
- 出来事の時刻: 受け取ったときに UTC に揃える。読めない時刻は 400 (Node 版は届いた文字のまま書き、`+09:00` と `Z` が混ざると順が狂う)。乗車は、この PC の日付で数える
- 位置: 時刻は UTC に揃え、読めなければ 400。`DELETE /api/locations` の `older_than` も、時刻でなければ 400 (Node 版は文字のまま比べ、全部を消すことがある)。
  まとめたあとの点をもう一度送られても重ねない。場所の名前をまとめて調べるのは同時に 1 つだけ (409)
- 横断検索: Actio に届かなくても、手元の記録だけで答える。抜けたものは `unavailable` に入り、その控えは使い回さない
- 帰宅と出発: `rules` が配列でない、`config` がオブジェクトでない PUT は 400 (Node 版は、決まりを全部消す)
- 紹介 (`/.well-known/corpus-service.json`): `version` は動いている版、`health` は `/api/health`
- HTTP: `/api/metrics/memory` は `rss` だけを返す (JS のヒープが無い)。読む側の Excubitor は、無い項目を空として扱う
- 入れないもの (計画書の 7 章): Alexa、Legatus の古い経路。手引きの一覧と、プライバシーの設定の `legatus_enabled` からも外した
- 本文が JSON のオブジェクトでないとき (`null` や配列) は、空のオブジェクトとして読む (Node 版は `null` で 500 になる所がある)
- 受け口の鍵は、かかる時間から中身を推せない比べ方をする
- LLM: 通信に失敗したときの文が違う (`fetch failed` ではなく `Gamma: cannot connect to …` のように、相手と理由が入る)。
  相手が失敗の本文に API の鍵を写して返したら `***` に直す。転送 (3xx) には従わない (鍵を別の相手へ送らないため)
- LLM: CLI の出力は 32 MiB まで (Node 版は上限なし)。時間切れでは CLI が起こした孫のプロセスも止める。
  依頼文を読み切らずに終わった CLI は、その終了コードと標準エラーで失敗にする (Node 版は、間が悪いと `write EPIPE` になる)。
  出力の途中で切れた文字も正しく繋ぐ (Node 版は、受け取りの切れ目の文字が化けることがある)
- LLM: 設定は頼むたびに DB から読む (Node 版は起動と PATCH のときに読んで持っておく)。Concordia への転送は 1 本ずつ順に送り、64 件より多く溜まったら捨てる
- LLM の設定の PATCH: `tasks` と `bins` がオブジェクトでないときは無視する (Node 版は、文字列を渡すと 1 文字ずつの設定を作る)
- 待ち行列: 本体が終わるとき、動いている仕事を打ち切ってから終わる。`server/queue.ts` の `ConcurrentPool` は使われていないので移していない
- gcloud: 1 回 60 秒で諦める。返ってきた鍵の名前が決まった形 (英数字と `/ - _ . :`) でなければ使わない (Windows では cmd.exe を通るため)
- DB: LINE の中継の 3 表 (`line_relay_*`) は、Node 版では初めて使うときに作られる。C++ 版は起動時に作る
- DB: Actio のタスク番号の表 `actio_task_ids` は起動時に作り、手元の古い表の番号を取っておく (Node 版は初めてタスクを引くとき。形と行は同じ)
- DB: `word_clouds.origin_bookmark_id`・`transit_rides.gps_end_id`・`tasks.due_at` が無いほど古い DB は、Node 版でも起動できない
  (列を足す前に索引を作ろうとする)。C++ 版も直していない
- 本文の大きさ: 上限を書いていない経路は 1 MiB まで (Node 版は無し)。取り込み (`/api/import`) は 256 MiB まで
- ブックマーク: HTML の無い行 (本文なしで取り込んだもの) の `/html` と再要約は 404 (Node 版は `/html` が 500 になり、再要約は積んでから失敗する)
- ブックマーク: 取り込みで、もうある URL の HTML はファイルに書かない (Node 版は、どの行からも使われないファイルが残る)
- ブックマーク: 同じ URL の保存が同時に来ても 1 行だけ作る (Node 版は、取りに行っている間に重なると 2 行になる)
- スマホの共有: 裏で同時に取りに行くのは 2 つまで。256 個を超えて溜まったら、記録を残して捨てる
- 外の取得: 中国語・韓国語の古い文字コード (gbk・gb18030・big5・euc-kr) は `unsupported charset` にする。EUC-JP の補助漢字は U+FFFD にする。
  壊れたバイト列の置き換え方は WHATWG の決まりに従う (Node 版の ICU と細かい所が違う)
- 外の取得: 日本語などのホスト名の大文字・小文字と全角のそろえは、よく使う範囲だけ。つなぐ先のアドレスは必ず調べるので、守りは同じ
- 外の取得: 証明書の名前が違うときの文面は OpenSSL のもの
- 外の取得: 認証局は OS が信頼するもの (Node 版は Node が同梱するもの)。Windows は、手元に無い認証局を要るときに取り寄せるので、初めての相手では数秒待つことがある。
  取り寄せを止める設定 (`DisableRootAutoUpdate`) の PC では、手元に無い認証局の相手へはつながらない。
  確かめは Portus の `tls_trust_system_roots` (`lib/portus/spec/feature/tls-system-roots.md`) に任せる
- MCP とフック: 入力の頭に付いた BOM は読み飛ばす (Windows の PowerShell 5.1 が付ける。Node 版はその行に答えない)
- ページ情報とドメインの辞書: ページは `net/public_fetch.hpp` を通して取る。公開でないアドレス (名前の引き先と転送先も) には行かず、
  取れなかったときと同じ扱いにする (Node 版は調べない)。転送は 5 回まで (Node 版は 20 回)。ページは書かれた文字コードで読む (Node 版は必ず UTF-8)。
  4 MiB を超えたら頭だけを使う (Node 版は上限なし)。圧縮を断っても圧縮して返す相手は、取れなかったものとする
- ドメインの辞書: http(s) でない URL (`chrome-extension://…` など) からは行を作らない (Node 版は `https://<拡張の番号>/` を取りに行って失敗の行を残す)
- 要約・分類の失敗の文: JSON が読めなかった理由と、通信に失敗した理由の文が違う (その前後の文は同じ)
- 要約: 依頼文を 30,000 文字で切るときに絵文字の途中に当たれば、その絵文字ごと落とす (Node 版は片割れが残る)。
  入れ子が数千段の HTML でも読める (Node 版は、深さによって失敗する)
- 傾向と候補: 「直近 n 日」(`days`) は前後 20000 日で止める (Node 版は、とても大きな数で応答が返らなくなる)
- 傾向: GitHub のコミット数は、同じ相手の中の転送 (名前の変わったリポ) にだけ従う。覚えておく結果は 32 通りまで。失敗の文面は違う
- 傾向: 歩いた距離の三角関数は標準ライブラリのもの (V8 と最後の桁が違うことがある。応答は小数 2 桁なので、見比べでは差が出ていない)
- ディグ: 検索結果のページは `net/public_fetch.hpp` を通して取る (転送は 5 回まで、4 MiB を超えたら頭だけ)。同時に取るのは 2 つまで。
  宛先は `MEMORIA_DUCKDUCKGO_BASE`・`MEMORIA_BING_BASE` で変えられる (見比べの偽の相手のため)
- ディグ・ワードクラウド: JSON が読めなかった理由の文が違う (その前後の文は同じ)。500 文字で切るので、続く返事の切れ目もずれる
- おすすめ: 同時に作るのは 4 回分まで (取り消したあとも走っている回を数える)。5 回目からは順番を待ち、待ちが 4 つを超えたら失敗にする (Node 版は、いくつでも重なる)
- おすすめ: 材料を集めるのは応答を返したあと (Node 版は返す前)。集めるのに失敗すれば、どちらも回の失敗として残る
- 除外語・ディグのテーマのまとめ: 語の終わりの Σ も σ にする (Node 版は ς)
- 位置: `/ws/locations` は、そのままのパス (クエリは可) だけを受ける (Node 版は、その文字で始まるパスを全部受ける)。
  形の違う切り替え要求の失敗の本文と、ほかのパスへの切り替え要求の断り方 (Node 版は黙って切る) が違う。サブプロトコルは選ばない。
  相手から届く 1 通は 4 KiB まで。送った文が 16 MiB 溜まった相手は切る
- 位置: 送られてきた時刻やユーザーの名前が空文字列のとき、WebSocket でも DB に書いたのと同じ値を流す (Node 版は空のまま流す)
- 作業場所: 場所の名前の問い合わせ (`resolve-place`) は転送を追わず `place api 302` のように返す。応答は 1 MiB まで。通信と JSON の失敗の文が違う
- 作業場所: WiFi の名前の大文字と小文字は、英字だけを同じに扱う (Node 版は、アクセント付きの字や全角の英字も)
- WiFi: `netsh` などは 10 秒で諦める。`SSID :` の後ろが空白だけなら、名前は無いものとする (Node 版は空白 1 文字の名前になる)。Mac は読まない
- 場所の名前: 届いた点は 1 つずつ順に調べる (Node 版は重なって、同じ場所を 2 度聞くことがある)。1000 点より多く溜まったら、残りは次の起動か `resolve-all` に回す
- 場所の名前: 本体が終わるときに途中だった点は、調べていないまま残して次の起動で調べる。`resolve-all` の間 (`step_ms`) は 60 秒まで
- 場所の名前・駅の検索・WiFi からの位置: 転送には従わない。通信と JSON の失敗の文が違う。住所や名前が文字列でない返事は、無いものとする (Node 版は途中で失敗する)。
  宛先は `MEMORIA_GOOGLE_PLACES_BASE`・`MEMORIA_GOOGLE_MAPS_BASE`・`MEMORIA_GOOGLE_GEOLOCATION_BASE`・`MEMORIA_HEARTRAILS_BASE` で変えられる (見比べの偽の相手のため)
- 駅の検索: 距離 (`distance_m`) は、三角関数の部品の違いで最後の桁が違うことがある。
  位置が 1 つも無いとき (と距離が同じとき) の並びは、名前の文字コードの順 (Node 版は、動かしている PC の言語の並び)
- WiFi からの位置: 間隔は 60 秒から 1 日まで。環境変数の数が読めなければ既定に戻す (Node 版は間を置かずに動き続ける)。Google への問い合わせは 10 秒で諦める (Node 版は上限なし)
- 使ったアプリ (Windows): PowerShell を起こさず、Win32 を直接読む。Node 版の台本は、書き換えられない変数 `$PID` に代入するので、
  実際には 1 行も入っていなかった見込み (実機では未確認)。C++ 版では、設定を入れてあれば入り始める。名前は `Get-Process` と同じ、`.exe` の付かないもの
- 使ったアプリ (Linux・macOS): `xdotool`・`ps` は 10 秒で諦める (Node 版は上限なし)
- Steam: 裏で名前を引くのは 1 本だけ。頼まれたときに動いていれば、終わってからもう一度見る (Node 版は重なって、同じ番号を 2 度引くことがある)。
  転送には従わない。通信に失敗した理由の文は違う。設定ファイルは 64 MiB・入れ子 100 段まで。
  宛先は `MEMORIA_STEAM_API_BASE`・`MEMORIA_STEAM_STORE_BASE` で変えられる (見比べの偽の相手のため)
- 控えを取る間隔: 前の回が終わっていなければ、終わってから次を取る (Node 版は重なる)。PC が眠っていた間の回は取り返さない
- 作業一覧: GitHub の返事は 1 つ 30 秒・16 MiB まで (Node 版は上限なし)。転送は同じ相手の中だけで従う。通信と JSON の失敗の文は違う
- 稼働の記録: 停止の記録は、合図を受けてすぐに書く (送りかけの応答を待つ時間は入らない)。Ctrl+Break・ログオフ・シャットダウンでも残す。
  Windows 以外の SIGHUP では残らない (Node 版は残す)
- RSS: 5 MiB を超えるフィードは、そこで受け取るのをやめて `feed too large (over 5242880 bytes)` にする (Node 版は全部受け取ってから、その大きさを書く)
- RSS: 登録した直後の取得は 4 つまで同時 (待ちが 256 個を超えたら、次の決まった回に任せる)。その後の採点は 1 本にまとめるので、
  続けて登録しても同じ記事を 2 度採点しない (Node 版は登録ごとに採点が走り、重なった記事を重ねて頼む)
- RSS: 本体が終わるときに途中だった取得と採点は、失敗として行に残さない
- RSS: 相手のいないサロゲートの番号 (`&#xD800;` など) は、その場で U+FFFD にする (Node 版は、トレンドの語なら `URI malformed` で全体が失敗し、`meta_json` の中では `\ud800` と書く)
- 食事: 起動時の解析の積み直しは、写真のあるものだけ。写真の無いもののやり直し (`/reanalyze`) は「photo file missing」の失敗にする
  (Node 版は、写真の置き場のディレクトリを見せて解析させ、手で入れた内容とカロリーを上書きすることがある)
- 食事: 写真の要求の本文は 16 MiB・部分は 32 個・文字の欄は 1 MiB まで。超えたら 413 (Node 版は、写真の 12 MiB のほかに上限なし)。
  同じ名前の欄が 2 つあれば後のものを使う (Node 版は先のもの)。写真を書けなかったときの理由の文が違う
- 食事: 写真の名前がディレクトリの外を指す行は、写真が無いものとして扱う (Node 版は調べない)
- 食事: 写真の日時の年は 3 万まで
- 写真の位置: 緯度が 90 度、経度が 180 度を超えるものは、位置が無いものとする (Node 版はそのまま使う)
- 写真の位置: 度と分しか無く、向きの札が数で書かれたものは、位置が無いものとする (Node 版は、向きの数を秒として読む)。
  `meta` の箱が無い HEIC は、Exif が無いものとする (Node 版は、応答が返らなくなるものがある)
- 時刻: 夏時間の終わりに 2 度ある時刻は、どの領域でも先のほうにする (Node 版と同じ。前は後のほうになることがあった)
- 買い物: 設定の URL が読めないときは、理由を付けて 400 にする (Node 版は 500)
- 買い物: 毎日の一覧の、店の名前の順は、大文字と小文字・ひらがなとカタカナ・全角と半角を同じ字とみなした、文字コードの順
  (Node 版は ICU の日本語の順。漢字どうしや、濁点・小さい字のあるカナで並びが違うことがある)
- 買い物: 保存した一覧は、日付と 2 つの並びがあることだけを確かめて返す (Node 版は 1 件ずつ形を確かめ、違えば 500)
- 買い物: `<?xml … encoding="">` に書かれた文字コードも見る (Node 版は見ない)
- 本: 新刊を追う著者とシリーズの、冊数と評価が同じものの順は、`js/sort_key.hpp` の順 (Node 版は動かしている PC の言語の並び)。
  設定した数より多いときは、どれを追うかも変わることがある。薦める本の種にする著者と札も同じ
- 本: 書誌の相手の返事で、題名などが文字列でないものは無いものとする (Node 版は途中で失敗する)。通信と JSON の失敗の文は違う。
  宛先は `MEMORIA_GOOGLE_BOOKS_BASE`・`MEMORIA_NDL_SEARCH_BASE`・`MEMORIA_OPENBD_BASE`・`MEMORIA_RAKUTEN_BOOKS_BASE` で変えられる (見比べの偽の相手のため)
- 本: 10 桁の ISBN の途中に X があれば、ISBN ではないものとする (Node 版は、終わりが NaN の 13 桁に直して残す)
- 本: 書誌の相手への要求は、Node 版と同じく公開のアドレスだけにつなぎ、転送を 5 回まで追う (`net/public_fetch.hpp`)
- 本: 題名の終わりの Σ は σ にそろえる (Node 版は ς)。感想と理由を決まった長さで切るとき、楽天の ID の終わりの 4 文字を見せるときに、絵文字の途中に当たれば、その絵文字ごと落とす
- 本: 取り込みの本文は 64 MiB まで (Node 版は 2,000 万文字までのほかに上限なし)。本体が終わるときに途中だった仕事は 503 `stopping`
- 本: 週に 1 度の見直しの 2 回目からは、起動から 11 分・21 分…後に見る (Node 版は 10 分・20 分…後)
- 日記の集計: Node 版は `app_samples.input_active` を読むが、その列を作る所がどこにも無いので、`GET /api/diary/:date` と日記の生成が必ず失敗する (500)。
  C++ 版は、列があれば使い、無ければ入力の時間 (`active_minutes`) を null (分からない) として集計する。見比べでは、種で列を足してから比べる
- 日記の集計: ディグの要約などを決まった長さで切るとき、絵文字の途中に当たれば、その絵文字ごと落とす (Node 版は片割れが残る)
- 日記の大きな列のファイル: 日付の形 (`2026-01-02`) でない行のものは、読み書きも削除もしない。移行でも列に残す (経路は日付の形しか受けないので、どこからも読まれない)。
  書くときはディスクへ書き切ってから置き換え、全部済んでから DB を確定する (Node 版は書き切るのを待たない)
- 日記の GitHub: 転送は同じ相手の中だけで従う。通信と JSON の失敗の文は違う
- 日記の生成: 材料の文のうち、入力の時間を記録していない DB では「(入力アクティブ: …)」を書かない (0 分と書くと、作業していなかったと読まれるため)
- 日記の生成: 依頼文や本文を決まった長さで切るとき、絵文字の途中に当たれば、その絵文字ごと落とす (Node 版は片割れが残る)
- 日記と週報の失敗の文: 通信・JSON・DB の失敗の理由が違う (その前後の文は同じ)
- `diary.ts` の `generateDiary` と `composeSummary` は、どこからも呼ばれていないので移していない (同じ働きをする `lib/queues.ts` のほうを移した)
- WebPush: 公開の https の相手にだけ送る (Node 版は、購読に書かれた URL ならどこへでも送る)。1 台ごとに 10 秒で諦める (Node 版は上限なし)。転送には従わない (Node 版と同じ)。
  宛先は `MEMORIA_PUSH_SERVICE_BASE` (`http://<IP アドレス>:<ポート>`) で差し替えられる (見比べの偽の相手のため)
- WebPush: 本文が 4,079 バイトを超えたら送らずに失敗にする (Node 版は分けて暗号化して送るが、Push サービスは 4,096 バイトまでしか受けない)。
  鍵の一部が 16 バイトより長い購読 (今のブラウザは作らない) も失敗にする。通信と暗号の失敗の文は違う
- WebPush: `vapid.json` を作るときは、ほかの利用者から読めないようにする (Windows では、利用者のフォルダの権限のまま)
- 知らせ: 送るのは裏の 1 本だけ。64 個を超えて溜まったら、記録を残して捨てる。長さで切るときに絵文字の途中に当たれば、その絵文字ごと落とす
- LINE: 長い文を 5000 字で切るときに絵文字の途中に当たれば、その手前で切る (Node 版は割る)。転送には従わない。10 秒で諦める。
  宛先は `MEMORIA_LINE_API_BASE` で変えられる (見比べの偽の相手のため)
- LINE の連携: 失敗の記録に、例外の名前も出さない (「何に失敗したか」だけ)。入れ子が 256 段を超える本文は 400 にする
- MQTT の broker: 今の Node 版は、aedes 1.x で要るようになった `listen()` を呼んでいないので、つないできた端末に返事をせず、位置も届かない。
  C++ 版は動く。見比べでは、Node 版の側でそれを呼んでから比べる (`parity/fixtures/aedes-shim.mjs`)
- MQTT の broker: 位置を受けるだけで、ほかの端末へは配らない (Node 版は普通の broker として配る)。購読は QoS 0 で認めるが何も届かず、
  retain・切れたときの伝言 (will)・前の続き (session) も持たない。友だちの位置を端末どうしで見せ合う使い方はできない
- MQTT の broker: 1 つの文は 256 KiB、つなぐ端末は 64 台まで。待ち受けられないとき (番号がふさがっているなど) は、記録を残して本体は動き続ける (Node 版と同じ)
- MQTT: 届いた位置の座標は記録に出さない (Node 版は `insert id=… (35.68120, 139.76710)` を出す)。購読のほうで届いた位置も、すぐに場所の名前を調べる (Node 版は次の起動まで調べない)
- MQTT の購読: `mqtt://` だけ。本文の JSON の入れ子は 256 段まで。つなぎ直しの記録の文が違う
- 天気: 相手への転送には従わない。返事は 1 つ 4 MiB まで。通信と JSON の失敗の文は違う (相手の状態を書いた `open-meteo: 503 Service Unavailable` の形は同じ)。
  宛先は `MEMORIA_OPEN_METEO_BASE`・`MEMORIA_METNO_BASE`・`MEMORIA_OPENWEATHERMAP_BASE`・`MEMORIA_WEATHERAPI_BASE` で変えられる (見比べの偽の相手のため)
- 天気: 突き合わせで、時刻の読めない点を返した相手は、その相手だけの失敗にする (Node 版は、全体が失敗するか、読めない時刻の行ができる)。数でない雨量と確率は無いものとする
- 天気: 雨の知らせの 2 回目は、起動から 30 分 15 秒後 (Node 版は 30 分後)
- 判断ルール: ルールと記録は 1 つにまとめて確定する (Node 版は 1 行ずつ)。LLM の返事を待つ間に別の判断が進んだときは、候補の回数を今の行から数える (Node 版は待つ前の行から数えて、先の分を消すことがある)
- 判断ルール: 卒業の割合の集計 (`stats`) は、Memoria のどこからも呼ばれていないので移していない。撤回したルールの一覧は、依頼文に使われていないので渡していない
- 天気 (Node 版と同じままにした所): `/api/weather/today` と `/api/weather/ensemble` は、`lat`・`lon` を書かないと緯度 0・経度 0 の天気を返す (`Number(null)` が 0 になるため、
  設定で決めた場所と GPS は使われない)。画面は書かずに呼んでいる。直すなら `weather/asked_location.cpp` の `asked_location` で、書いていない項目を「無い」と読む
- ブリーフィング・運行情報: 相手への転送には従わない (Hora も)。通信と JSON の失敗の文は違う (相手の状態を書いた `train delay: 503 Service Unavailable` の形は同じ)。
  宛先は `MEMORIA_TRAIN_DELAY_BASE`・`MEMORIA_AIR_QUALITY_BASE`・`MEMORIA_P2PQUAKE_BASE`・`MEMORIA_JMA_BASE`・`MEMORIA_YAHOO_TRANSIT_BASE` で変えられる (見比べの偽の相手のため)
- ブリーフィング: 相手の返事の項目が欠けていたときの文が違う (路線名の無い返事は `unexpected payload`、会社名が無ければ書かない。Node 版は `undefined 山手線` や JS の例外の文が出る)。
  題名を長さで切るときに絵文字の途中に当たれば、その絵文字ごと落とす (Node 版は片割れが残る)
- ブリーフィング・帰宅と出発: 2 回目に見るのは、1 回目から 1 分後 (Node 版は、起動からちょうど 1 分後。その後はどちらも 1 分ごと)
- 運行情報: 取れなかった理由を記録に残す (Node 版は残さない。応答はどちらも `source_fetch_failed`)
- 帰宅と出発: 古いきっかけの移し替えと、画面からの保存は、それぞれ 1 回の書き込みで確定する (Node 版は設定を 1 つずつ)
- 禁止語の検査: 語の終わりの Σ の小文字 (ς) も σ とみなす (Node 版は、語を続けて書かれると見逃すことがある)。ほかの規則は、当たる文も場所も Node 版と同じ
- AI ハブ: 作業の記録のファイル (`MEMORIA_SESSION_LOG_DIR`) は、日付が `2026-01-02` の形のときだけ探す。16 MiB を超えるものは無いものとする
- AI ハブ: 依頼文・Tabula へ送る題名やタグ・ファイルの名前を決まった長さで切るとき、絵文字の途中に当たれば、その絵文字ごと落とす
  (Node 版は片割れが残り、Markdown の書き出しは 500 になることがある)
- AI ハブ: ネタの出所の `repo` が文字列でないときは、無いものとする (Node 版は、LLM に書かせたあとで失敗する。行を手で直したときにしか起きない)
- AI ハブ: ナレッジの記事の受け取り (`/api/ai/articles/imports/:key`) は 16 MiB まで (Node 版は上限なし)
- AI ハブ: 記事と助言は別々に時刻を見る。片方が動いている間に来た同じ仕事の回は、終わってから見る (Node 版は重なる)
- Tabula: 返事は 4 MiB まで。通信に失敗したときの文は違う
- タスク: Actio の一覧は 500 件ずつ、本文も付けて、最後のページまで読む (Node 版は最初の 100 件だけ)。途中のページが失敗したら、一部だけを返さずに失敗にする
- タスク: Actio の設定 (`ACTIO_URL`) が無い・届かない・断られたとき、タスクの口は 502 と短い理由を返す (Node 版は理由の無い 500)。手元の古い表には戻らず、
  何も書かない。詳しい理由は本体のログに残る (鍵と番地は入らない)。タスクの口は全部の往復で 9 秒、ほかは 1 往復 15 秒で諦め、転送には従わない。返事は 64 MiB まで
- タスク: `MEMORIA_TASK_BACKEND` は `actio` だけ。`sqlite` (手元の表に置く古い動き) は、知らない名前と同じ扱いで失敗にする
- タスク: `POST /api/tasks` の `request_key` を Actio の `sourceRef` に使い、出し直しで二重にしない (Node 版は毎回新しい鍵)
- タスク: 分類を外す口の名前は、`%` を 1 度だけ戻す (Node 版は 2 度戻すので、`%` の入った名前を外せない)
- タスク: 新しいタスクを Discord へ流す働きは移していない (`_skip_discord_notify` は受け取って無視する)
- タスク: Actio の期日が文字列でないとき、並べられないので 500 にする (Node 版は、並べる順によっては通る)
- 知らせの受け口: 応答の `alexa` はいつも `{ "status": "disabled" }` (Alexa は移さない。Node 版で設定していないときと同じ)
- 作業の委託: 設定 `llm.task_runner` が `concordia` のとき、`llm.concordia.module_path` の JS の部品は読み込めないので、Concordia の HTTP の口
  (`/v1/spawn`・`/v1/sessions`・`/inject`) を直接呼ぶ。宛先は `MEMORIA_CONCORDIA_URL` (既定は `http://127.0.0.1:17330`)。
  要求の形と失敗の残し方は Node 版の `concordia-spawn-client.ts` と同じ。ログの 2 行は、部品の置き場所の代わりに番地になる
- 作業の委託: 同時に 8 つまで。超えたら 400 (Node 版は上限なし)。止めるときと 30 分を過ぎたときは、孫のプロセスまで止める (Node 版は CLI だけ)
- 作業の委託: 本体が終わるときは、走っている作業を止めて `cancelled` にする (Node 版は、行が `running` のまま残り、CLI は走り続けることがある)。
  再起動での続きはしない (依頼を 2 度実行しないため)
- 作業の委託: 要約を決まった長さで切るとき、絵文字の途中に当たれば、その絵文字ごと落とす (Node 版は片割れが残る)
- 全体検索: 言葉の終わりの Σ は σ にする (Node 版は ς)。抜き書きは、絵文字の途中で切れたら Node 版と同じく片割れを `\ud83d` の形で残す
- Tabula: 保存した Notion のページのチェック欄は、印の付いたものだけを済みにする (Node 版は、印の無いものも済みとして写す)
- Tabula: 中継・取り込みの本文は 16 MiB まで (`/tabula/*` は Node 版と同じ 12 MiB。超えたときの本文は、ほかの経路と同じ文)。中継する応答は 64 MiB、文書の読み取りは 32 MiB まで
- Tabula: 保存した HTML のファイルが無い・置き場の外を指すときは、どちらも 502 にする (Node 版は、外を指すものだけ 400。無いときの文に、ファイルの場所が入る)
- Tabula: 形の違う項目 (文字列でない題名など) の失敗の文は違う (状態コードは同じ)
- Tendentia: 転送には従わない。題名などを 300 文字で切るとき、絵文字の途中に当たれば、その絵文字ごと落とす
- 更新の監視: 設定の URL が読めないときは、理由を付けて 400 にする (Node 版は 500)
- 更新の監視: 選ぶ正規表現の手間が掛かりすぎる版の名前は、その相手の失敗にする (Node 版は応答が返らなくなる)
- 更新の監視: GitHub の返事で、文字列でないタグや説明は無いものとする (Node 版は、その相手が失敗する)。説明や依頼文を決まった長さで切るとき、
  絵文字の途中に当たれば、その絵文字ごと落とす。通信と JSON の失敗の文は違う
- 更新の監視: GitHub の API の宛先は `MEMORIA_GITHUB_API_BASE` で変えられるが、公開のアドレスに限る
- 開発量: GitHub の転送は同じ相手の中だけで従い、Revisor の転送には従わない。返事は GitHub が 16 MiB、Revisor が 64 MiB まで (Node 版は上限なし)。通信と JSON の失敗の文は違う
- 開発量: 頼まれて集めている間に 1 時間ごとの回が来たら、その回は飛ばす (Node 版と同じ)。本体が終わるときは途中で打ち切り、失敗として残さない。
  検索の間 (2.5 秒) は `MEMORIA_GITHUB_SEARCH_GAP_MS` で変えられる (見比べのため)
- コード量: `npm run code-volume -- …` の代わりに、`server/` で `memoria-server code-volume …`。引数・出力・控えのファイルは同じ。1 回の問い合わせは 60 秒で諦める (Node 版は上限なし)
- MCP: 形の違う頼みごと (`name` が無い `tools/call` など) は `-32602` と短い文で断る (Node 版は `-32603` と、部品の出す長い文)。`task` 付きの呼び出しは、付いていないものとして扱う
- MCP: 本体への要求は 1 つ 120 秒・返事は 256 MiB まで、同時に 4 つまで (Node 版は上限なし)。通信に失敗したときの文は違う
- MCP: 10 MiB を超える行は、その行だけを捨てる (Node 版は、溜めていた分を全部捨てる)
- MCP: 検索の語の終わりの Σ も σ とみなす。HTML の抜き書きを決まった長さで切るとき、絵文字の途中に当たれば、その絵文字ごと落とす
- フック: `MEMORIA_URL` の終わりの `/` は落とす。`MEMORIA_GIT_HOOK_DEBUG=1` は、依頼のフックでも理由を標準エラーに出す
- git のフック: 入れるファイルは `post-commit` の 1 つだけで、実行ファイルの場所を書き込む (場所を変えたら入れ直す)。画面に出す文は英語
- 支出: 通信に失敗した理由と、JSON が読めなかった理由の文が違う (形が違うときの文は同じ)。Quaestor の返事は 64 MiB、LLM の返事は 4 MiB まで
- 支出: `QUAESTOR_URL` と助言の番地に書いた利用者の名前とパスワードは送らない (Node 版は、書いてあれば必ず失敗する)
- 支出: 助言の送り先は、番地の相手 (名前と番号) をそのままに、道だけを足して作る (ふつうの番地では同じ)
- 支出: 時刻の無い記録と GPS を突き合わせるとき、同じ日の点は 1 度だけ引く (結果は同じ)
- 使用量: 記録の 1 行は 64 MiB・JSON の入れ子は 256 段まで。超えた行は飛ばす (使用量の行は数 KB なので、金額は変わらない)
- 設定に書く正規表現: Node 24 から使える `(?i:…)` と、選択肢ごとの同じ名前の組 `(?<n>a)|(?<n>b)` は、読めない書き方として断る (Node 22 までと同じ)
- 使用量: 本文に U+2028・U+2029 のある記録も数える。Node 24 では readline がそこで行を割るため、Node 版はその応答を数え落とす (Node 22 までは同じ結果)
- 使用量: 記録を開けなかったときに `llm_usage_sources.error` に残す文が違う (画面には数だけが出る)
- 使用量: Genius・手元の LLM・Concordia への要求は転送に従わない。Genius と手元の LLM は順番に聞くので、`source_errors_json` の並びがいつも同じになる
- 使用量: 利用者のフォルダは `HOME` (Windows は `USERPROFILE`) だけから決める。無ければ、記録は無いものとする
- 使用量: 本体が終わるときは読み取りを途中でやめる。読み終えた記録の分は残り、続きは次に押したときに読む
- 画面: `/ui/*` は C++ 版だけにある。画面が中で呼んだ API の失敗は、API の番地で「エラー」に残す
- 画面 (ブックマーク): 「すべて」の横の数は、絞り込んでいても全部の件数 (前の画面は、絞り込んだ件数)。書き出しは「選んだもの」と「全部」の 2 つのボタンに分け、設定の「データ」からここへ移した
- 画面 (ブックマーク): 詳細の番地は `?open=<番号>`。もう無い番号なら、何も開かない
- 画面 (語): 「今後出さない」と決めた語は、次に開いたときも出さない (前の画面は、開き直すとまた出る)
- 画面 (ノート): ほかのタブへ移ると Tabula の編集画面を閉じる (前の画面は、開いたまま隠していた)。よその Tabula を使う設定では、記事の一覧を出す (前の画面は、一覧を出す所が動いていなかった)
- 画面 (ディグ): 語の関係の図はサーバで並べて SVG で返す (力学の計算は前の画面と同じ。重なったときの乱数だけ、決まった向きにした)。「今後出さない」語は図からも除く
- 画面 (ディグ): 雲の親子は、丸い輪の図ではなく、字下げした木で出す (前の図は名前が重なり、外の輪が切れていた)。「全部」の横の数は出さない (前の数は、テーマの無いものを含んでいなかった)
- 画面 (ディグ): 語の窓の「ディグる」は下書きを入れて開き直すので、欄の書きかけに継ぎ足さない。テーマや前のディグを開いたときの書きかけは残る
- 画面 (ディグ): 「📖 辞書に追加」は、違う説明がもう書いてあれば、書き換えるか、つなぐだけにするかを聞く (前の画面は、黙って書き換えた)
- 画面 (語): 「辞書登録モード」の切り替えは無く、雲の語の窓に「この雲とつないで登録」がある。その語にもうメモがあれば、つなぐだけにする (前の画面は、メモを雲の名前で書き換えた)
- 画面 (辞書): つながりを外す前に確かめる。「今後出さない語」の一覧があり、また出せる (前の画面には、戻す所が無かった)
- 画面 (クレバーサーチ): 「全引用」は 100 件ずつ。引用の題から、ブックマーク・ディグ・辞書を開ける。応答の時間は下のひと言に出す
- 画面 (キュー): 動いている仕事は全部出す (前の画面は、最初の 1 つだけ)
- 画面 (Markdown): `mailto:` と `#` で始まるリンクは、文字のまま出す
- 画面 (日記): 「生成中」は、DB の `pending` ではなく待ち行列にあるかどうかで出す。前の画面は、日記の無い日にメモを保存すると `pending` の行ができて「生成中…」のままになり、「作成」を押せなかった。暦ではその日に ✎ を出す
- 画面 (日記): 月の 1 日が前の月からの週に当たるとき、その週の週報の印は前の月の一覧から出す (前の画面は、作ってあっても「+」のまま)
- 画面 (日記): 移動の時間は、時刻の戻る点と読めない時刻の点を飛ばして数える (前の画面は、1 つでもあると停止の時間が 0 分になる)
- 画面 (日記): ドメインの円グラフは横棒、移動と滞在も横棒にした。さかのぼりの AI ノートは別の画面 (`/ui/diary/ai-notes`) に分け、期間の始めの値は見ていた月にした (前の画面は 2026-04-01〜06-30 に決め打ち)
- 画面 (傾向): ドメインを押すと、ドメインの画面を開くだけにした (前の画面は、登録が無ければその場で分類の仕事を積んだ)。キーワードは、押すと語の窓が開き、「今後出さない」語は出さない
- 画面 (傾向): GitHub のコミット数は、あとから読み込む (相手の返事を待つ間も、ほかの札を見られるように)
- 画面 (目標): Actio にある個別の目標を出す (前の画面は、応答の `items` を読んでおらず、いつも出ていなかった)
- 画面 (目標): 事業の色は、`#rgb` と `#rrggbb` のときだけ小さな四角で出す (前の画面は、枠の色に文字列のまま入れていた)
- 画面 (タスク): 中身は `/ui/tasks/board` にあり、`/ui/tasks` は枠だけを先に出す (Actio の返事を待つ間も画面を出すため)。済みでないものを先に 200 件まで読む (前の画面は 100 件)。完了済みは、済みのものだけを読み直す
- 画面 (タスク): 触っていない期日は送らない。前の画面は、開いて保存するだけで、日だけの期日が消え、UTC の期日が時差の分ずれていた。日だけの期日は、時刻を付けずに出す
- 画面 (タスク): 目標の札を押すと、その目標の編集が開く (前の画面は、空の追加フォームが開いた)。分類の件数には目標も入る。削除の前に確かめる。カードに「人間」の印は出さず、「進行中」と「期限切れ」を出す
- 画面 (タスク): 「Actio にシェア」は詳細の中だけに置く。どのタスクも Actio にあるので、押しても何も変わらない。同じ理由で、フォームの「Actio にシェアする」は無い
- 画面 (天気): 決めた場所か、いちばん新しい GPS の天気を見る (前の画面は、緯度 0・経度 0 の天気を出していた)。API は Node 版のままで、`lat=auto&lon=auto` と書いて「指定なし」と読ませる
- 画面 (天気): 雨の確かめと突き合わせは、押したときだけ動き、結果は開き直すと消える (前の画面と同じ)。場所か鍵を変えたら、新しい場所の予報をすぐに取り直す
- 画面 (作業場所): 5 分ごとの自動のチェックインは `ui/assets/checkin.js`。位置情報をもう許してあるときだけ、どの画面でも動く (`ui/frame.cpp`)
- 画面 (アプリ): 「再分類」は AI の返事を待ってから答える (API が前からそうなっている)。返事が使えなければ、そのわけを出す
- 画面 (リポ): 押すと右の枠に、開いている PR と Issue の新しい 50 件と、直近のコミットを出す (前の画面は、札の中を開いて 5 件、「more」で 50 件)
- 画面 (交通): 駅の候補は、ブラウザの `<datalist>` で出す。結果の欄にも Google Maps へのリンクを置く
- 画面 (作業場所): 現在地のボタンは地図の欄の 1 つだけ。現在地か地図の場所を選ぶと、空いている名前と住所を調べて入れる
- 画面 (ログ > エラー): サーバが断った要求はサーバの記録だけに出し、このブラウザの記録には、サーバに届かなかった要求と JS の失敗だけを出す (前の画面は、同じ失敗が 2 行出た)。画面を移っても、タブを閉じるまで残る
- 画面 (ログ): 見ている日は番地 (`?date=`) にあり、開き直しても残る。AI への指示とディグと見たページは、続きを押すと足す (前の画面は 500 件や 200 件で切れ、その断りが無かった)。長い指示は頭だけを出してたたむ
- 画面 (ログ > Gemini): 調べものの控えは、この PC の時間帯の日付で分ける (前の画面は UTC の日付と比べるので、日本では朝 9 時までに貼ったものが、その日に出なかった)
- 画面 (ログ > ブラウジング): 「登録」のあとも、その日の一覧に留まる (前の画面はドメインの画面へ移った)。登録してあるドメインは、その画面へのリンクになる
- 画面 (支出): 消費傾向に「Quaestor から取り込む」がある (前の画面には無く、API だけだった)。通貨の合計・分類と支払い方の名前を日本語でそろえ、月ごとの合計を足した。助言は Markdown として出す
- 画面 (支出): 同意は、チェックではなくボタン。同意するまで「助言を作る」を出さない
- 画面 (開発量): 「今すぐ集計」のあと、集計が終わるまで 3 秒ごとに取り直す (前の画面は 3 秒後に 1 回だけ)
- 画面 (LLM): 期間・残りのグラフの長さとはじめは番地にある。会話は 50 件ずつ。残りのグラフは、同じ所に重なる点を飛ばす。用語を日本語にした (応答・会話・料金不明)
- 画面 (本): 評価の絞り込みは「お気に入りだけ / 全部の本」で、本棚は 60 冊ずつ。削除の前に確かめる (前の画面は、押すとすぐに消えた)。設定の数の欄を空にすると、いまの値のまま (前の画面は 0 を送った)
- Discord: 宛先は `MEMORIA_DISCORD_API_BASE` で変えられる (見比べの偽の相手のため)。変えていないときは、`wss://` でない Gateway にはつながない
- Discord: タスクの通知 (時刻と乱数のきっかけ・朝の棚卸し・`/task-review`・新しいタスクを #task へ流す働き・`/api/discord/notify-triggers*`) は移していない (計画書の 7 章)。
  #monitor のカードに「次の通知まで」は出ない。画面の「通知トリガー」は、保存に失敗したと出る。設定に残っているきっかけは消さない
- Discord: 起動のときにつながらなければ、間を延ばしながら (5 分まで) つなぎ直し続ける (Node 版は、本体を起こし直すまで諦める)。token が断られたときと、
  Developer Portal で許していないときは、どちらも諦めて記録に残す。始めからつなぎ直すたびに、行き先とその日の残りの回数を聞き、残りが無ければつながない
- Discord: 本文に混ざった `@everyone` などは、どの投稿と返事でも展開させない (Node 版は、決まったチャンネルへの投稿だけ)
- Discord: 書き換え・削除・印の前に、メッセージを読み直さない (Node 版は、覚えていなければ読む)。消えていれば、その要求の失敗で分かる
- Discord: 時刻で動く投稿は、チャンネルの用意が終わってから始める (Node 版は同時に始めるので、初めての起動では #monitor のカードが 1 分遅れる)。
  本の知らせは起動の 90 秒後と、そこから 10 分ごと (Node 版は 10 分・20 分…後)
- Discord: 発言の登録は同時に 2 つ、コマンドとボタンは 4 つまで。待ちが 64 個を超えたら、記録を残して捨てる (Node 版は上限なし)
- Discord: LLM の返事の題名・分類・期日が文字列でなければ、無いものとする (Node 版は、題名が数のときタスクを作ったあとで失敗し、返信しない)。
  決まった長さで切るとき、絵文字の途中に当たれば、その絵文字ごと落とす
- Discord: 添付の写真は、公開のアドレスからだけ取る (Node 版は調べない)。12 MiB を超えたら、食事の口が 413 で断る (Node 版と同じ文になる)
- Discord: `/recommend` で作っている途中に、別の所から作り直しが始まったら、先のほうは失敗にする (Node 版は、先のほうの結果も投稿する)
- Discord: 通信の部品が落とす本体を守る仕掛け (`process-guard`) は要らないので移していない
- 通信の記録: プロセスとソケットは Win32 から読む (Node 版は PowerShell)。実行ファイルの場所は、Node 版では取れなかったプロセスの分も出ることがある。Sysmon の種類 (`tcp`) は大文字にそろえる
  (Node 版は小文字のままなので、宛先の一覧に Sysmon から分かったプロセスが付かない)。記録が 1 件も無いだけのときは、失敗にしない (Node 版は「見つからない」を失敗と書く)。読めなかった理由の文は違う
- 通信の記録: 逆引きは OS の名前解決に聞く (Node 版は DNS サーバへ直接)。同時に 32 個まで。hosts などに名前がいくつもあるとき、どれを答えるかは違うことがある
- 通信の記録: 差し込み口の `meta.json` が `null` のものは飛ばす (Node 版は、まとめの全体が 500)。登録した宛先のうち ASCII でない名前の順は、文字コードの順
- 通信の記録: tshark が時間内に終わらないときは、孫 (dumpcap) まで止める (Node 版は tshark だけ)。標準エラーは終わりの 64 KiB だけを見る。出力を長さで切るとき、絵文字の途中に当たれば、その絵文字ごと落とす
- 通信の記録 (Node 版と同じままにした所): 宛先が IPv6 のとき、番地を最初の `:` で切るので、番地とポートの欄が崩れる
- ふるさと納税: 本文が JSON の `null` の要求は、400 と理由で断る (Node 版は理由の無い 500)
- ふるさと納税: 気になる品を直すとき、書かれていない項目は変えない (Node 版は、`memo` を書かずに `status` を変えるとメモを消し、`status` を書かないと必ず 500)
- ふるさと納税: 発送の知らせは、届けられなかったら印を付けず、6 時間後の回でもう一度知らせる (Node 版は、Discord につながっていなくても「知らせた」とする)
- ふるさと納税: 桁あふれの数 (`1e999`) は、書かれていないものとする。応答には、ほかの経路と同じく `cache-control: no-store` が付く (Node 版はこのアプリだけ付かない)
- ふるさと納税: AI の提案を待つ間も、ほかの要求に答える (Node 版は、このアプリの要求を 1 つずつ通すので待たせる)
- ユーザーアプリ: 一覧に出るのは本体に入っている「ふるさと納税」だけ。`MemoriaPlugin-Local` と、配信元から足したアプリは読み込まない
  (足す・版を変える・外すの経路 `/api/plugin-packages/*` は移さず、画面が呼ぶ `catalog` だけは「配信先はまだ設定されていません」と答える)。⟳ (`/reload`) は、今の様子を返すだけ
- 画面 (おすすめ): 「参考にならない」と決めたものは一覧に出さず、もうブックマークにあるものは「保存済み」と出す (前の画面は、開き直すと元に戻った)。保存に失敗したらわけを出す (前の画面は、失敗しても札を消した)。タブの名前の横の件数は出さず、一覧の上に出す
- 画面 (おすすめ): 動いている分析をやめて始めからやり直すときは、先に確かめる。「参考にならない」の理由は、窓の欄に書く
- 画面 (AI 記事): 記事は右の枠に開く。一覧は 30 件ずつ。絞り込みは番地に入る。🎲 のタグは、その日のうちは同じものを出す (前の画面は、絞り込むたびに変わった)
- 画面 (AI 記事・記事ネタ): 出所の印を出す (前の画面は、応答が並びなのに文字列として読もうとして、いつも出ていなかった)。「却下」は一覧に戻せないので、先に確かめる
- 画面 (更新クローラー・買い物): 設定は別の画面 (`…/settings`) に分け、サイトや店は 1 つずつ右の枠で直して保存する (前の画面は、全部の欄を並べて 1 度に保存)。保存した設定は同じ形になる。外すときは確かめ、その場で外れる
- 画面 (ニュース): 記事は「もっと表示」で 60 件より先も出す。記事を開くと既読になるのは `rss.js`。登録済みの「よく使うもの」は、ボタンでなく印にする。興味テーマの削除・全部の採点し直し・Discord への投稿の前に確かめる
- 画面 (ニュース): 興味テーマの重みに 0 を入れたら 0 で送る (前の画面は 1 になった)。採点できなかったら、わけを出す (前の画面は黙っていた)
- 画面 (買い物): 今日の一覧が壊れていて読めなくても、検索と「今すぐ更新」は使える
- 食事の画面: 編集では、触っていない欄を送らない (前の画面は全部を送るので、メモだけ直しても、場所の名前が「手動入力」に、AI の推定カロリーが手入力になった)。
  内容を空欄にすると AI の答えに戻り、メモを空欄にすると消える (前の画面は空欄を null で送り、API が読み飛ばしていた)。緯度と経度の片方だけなら断る (前の画面は黙って捨てる)。
  写真か登録のときに入ったカロリーは、内容を直しても API が書き換えない (Node 版も同じ)。画面では、その場合に「内容を直しても変わりません」と出す
- 食事の画面: 写真の登録では、食べた時刻を空にして出す。空なら、写真に書かれた日時、無ければ今になる (前の画面は今の時刻を入れて送るので、写真の日時が使われなかった)
- 食事の画面: 日付で絞るときは、この PC の時間帯の 1 日 (前の画面は UTC の 1 日で切るので、日本では朝 9 時までの食事が前の日に出た)
- 食事の画面: 写真は 1 枚ずつ、登録が済んでから次の窓を出す (前の画面は裏で送り、失敗すると入力が消えた)。答えの来ない解析の取り直しは、30 分でやめる (前の画面は、開いている間ずっと)
- 軌跡の画面: 地図の鍵が無くても、点の数と歩いた距離を出す (前の画面は出ない)。届いた点の分だけ足して描く (前の画面は、線を描かない設定だと毎回全部を描き直し、その点の距離を 2 度数えた)。
  前の時刻の点が後から届いたら、時刻の順に並べ直す。Google の地図の画面の CSP は、Google の文書の一覧に合わせて `'unsafe-eval'` を許す (画面に入った文字が動く `'unsafe-inline'` は許さない)
- 設定の画面: 枠ごとに「保存」を分け、その枠の項目だけを送る (前の画面は、どのタブで押しても全部を送っていた)。鍵は「設定済み」だけを出し、gcloud から取った鍵も欄に入れない
- 設定の画面に出さないもの: C++ 版で働きの無い設定 (タスクの Actio シェア・MCP の同時起動・Discord の通知のきっかけ・タスクの整理と確認の LLM) と、Alexa・Legatus。DB に残っている値は消さない
- 設定の画面: 数の欄を空にして保存すると、今の値のまま (前の画面は 0 として送り、範囲の下の端になる)。からだのこと (空なら消す) と、帰宅と出発の数は前と同じ
- 帰宅と出発: 知らせは 1 つずつ保存し、ほかの知らせは今の保存のまま残す (前の画面は、開いていた全部で置き換える)。試し送りに失敗しても、保存した内容は残して、わけを出す
- 画面: API の断りに `error` が無ければ `reason` を出す (LINE など)
- はじめての案内: 初めての端末では、画面を覆わずに小さな窓で誘う。見たかどうかは前と同じ場所 (`memoria.tutorial.shown`) に覚えるので、もう見た端末には出ない
- ふるさと納税: 前の画面の番地 (`/plugins/furusato-nozei` と末尾に `/` の付いたもの) は、`/ui/userapps/furusato` へ移す (303)。`app.js` は無い。拡張が呼ぶ `/plugins/furusato-nozei/api/*` は変えない。
  「届いた」は取り消せる。削除の前に確かめる
- 通信の記録の画面は、API の上限の 200 件までの中から絞り込む。登録の解除は、`%` の入った名前でも消せる
- ユーザーアプリの一覧・⟳ (読み直し)・配信元からの取得の画面は作らない (入っているのは 2 つだけで、読み直すものが無い)
- デスクトップ版: 自動更新は無い (メニューの「更新を確認」も)。Mac と Linux の版も無い
- デスクトップ版: 終わるときは本体に合図を送り、書き終えるのを待つ (Electron 版は `taskkill /F` ですぐ落とすので、停止の記録が残らなかった)。Electron 版が落ちると本体だけが残ったが、C++ 版は残さない
- デスクトップ版: 本体が答えないときは、わけを窓に出し、答えたら自動で開く (Electron 版は白い窓のまま)。本体が見つからないときは、待たずに出す
- デスクトップ版: 窓の中で開くのは自分の番地だけ。同じ窓でよその番地へ動くリンクも、既定のブラウザで開く (Electron 版は窓の中で開き、戻れなかった)
- デスクトップ版: 窓の大きさと位置を覚える (Electron 版は毎回 1440x900)。タスク マネージャーで自動起動を切ると、画面の印も外れる
- デスクトップ版: WiFi のチェックインは窓が頼む (前は画面の JS。`window.memoria.getCurrentWifiInfo` はそのまま使える)。`/` が前の画面のうちは両方が頼むが、結果は同じ
- デスクトップ版: 登録の名前とデータの置き場は Electron 版と別。切り替えるときは、Electron 版の自動起動を切ってから消すこと。画面が端末に覚えた印 (案内を見たなど) は引き継がない
- RSS: 取るのは、どこから頼まれても 8 本ずつ。1 回の巡回は 128 本までで、前に取ったのが古いものから選ぶ。採点している途中の記事は、ほかの採点が飛ばす (Node 版は同じ記事を二度採点することがある)
- 更新の監視: 一覧は、相手や要約が 1 つ済むごとに書く (Node 版は最後にまとめて書くので、途中で止まると済んだ要約も消える)。要約に失敗した版は次の巡回でもう一度頼む。1 つの相手の要約は 10 分、1 回の巡回の要約は 215 までで、残りは次に回す
- リポの見張り: 最後のコミット・PR・Issue・CI は並べて聞く。取れなかった項目は、前の値と前の控えを残す (Node 版は空にする)。利用の制限に当たったら、残りのリポは聞かない
- 朝の雨のまとめ: 予報を 1 つも取れなかった場所は、判断せずに外す。1 か所も確かめられなければ知らせない (Node 版は、予報の無いまま「心配なし」と知らせることがある)
- 通信の記録の、登録した宛先を外す口: `{key}` を 1 回だけ復号する。Node 版は 2 回復号するので、`%` を含む宛先を外せない。画面も 1 回だけ符号化して送る
- 起動: データの置き場は、一つの本体だけが使う。別の番号の口でも、同じ置き場で二つ目は起動しない (`spec/interface/chain.md`「残すもの」)。前の本体が終わりかけなら、10 秒まで待って起動する
