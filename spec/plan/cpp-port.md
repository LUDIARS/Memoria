# Memoria C++ 移行の計画

作成 2026-12-24。基点 `main` 1187cb1。経路・表・環境変数の一覧は [cpp-port-inventory.md](cpp-port-inventory.md)、
続きをやる人への現状は [cpp-port-handover.md](cpp-port-handover.md)。

Node + TypeScript の本体 (`server/`) を C++ の実行ファイル `memoria-server` (`native/server/`) に移す。
目的は LUDIARS のほかの移行と同じく、常駐する V8 のメモリを無くすことと、npm の依存ツリーを取り込まないこと。

- **変えないもの:** HTTP の経路・状態コード・JSON の形とキーの順、ポート 5180、DB ファイル (`data/memoria.db`) と表、
  `data/` の中のファイル、`app_settings` のキー、環境変数の名前、外から呼ぶサービスとの約束 (4 章)
- **変えるもの:** 画面 (5 章)、プラグインの仕組み (3.3)、読み込む言語 (TS / Node → C++)
- Node 版は最後の段まで消さない。切り替え・本番データの操作・Node 版の削除は K.M. の返事をもらってから

## 1. 前提

| 項目 | 前提 | 出どころ | 違ったときに変わる所 |
|---|---|---|---|
| 全体 | TS は全部無くす | K.M. の方針 (C++ 化を全体で進めて TS を全廃) | — |
| 画面 | React も TS も使わず、C++ (Portus の `markup.hpp`) が HTML を返す。ブラウザに残すのは手書きの小さな JS だけ | K.M. 2026-12-24「2はそれで」(7 章) | — |
| DB | SQLite のまま。個人データは手元に閉じる | リポの `CLAUDE.md` | PostgreSQL にするなら A1 と各 repository の書き直し |
| 土台 | Portus (HTTP・WebSocket・JSON・HTTP クライアント・ログ・WebPush・MQTT 購読)、Lapilli (`cpp/sqlite`、`native` の子プロセスと one-shot)、Lorica (守り) | Genius / Ostiarius / Actio の移行と同じ | — |
| 言語の版 | C++23 (いまの Portus が要る) | Portus `cpp/README.md` | — |

## 2. いまの本体

| | 量 |
|---|---|
| `server/` の TS (テスト・画面を除く) | 約 53,000 行。うち `db.ts` が 5,682 行、`diary.ts` が 2,024 行 |
| HTTP | 385 経路 + 静的配信 + WebSocket `/ws/locations` |
| DB | 77 表 (+ blackbox 2 表、プラグインの DB) |
| 画面 (`server/public/`) | TS 約 19,900 行 (うち `app.ts` 13,086 行)、CSS 約 6,900 行、HTML 1,872 行 |
| テスト | 99 ファイル / 約 500 件 (`node:test`)。`db.ts`・`diary.ts`・`routes/` の大半にはテストが無い |
| まわり | MCP サーバ 348 行 (10 ツール・1 リソース・2 プロンプト)、デスクトップ (Electron) 約 700 行、Chrome 拡張 (JS) 約 1,140 行、フック 5 本、CLI 3 本 |

### 2.1 受け口

| 受け口 | 中身 | C++ での持ち方 |
|---|---|---|
| HTTP 5180 | Hono。全インタフェースで待ち受け、CORS は `/api/*` に `*`、`secureHeaders`、アクセスログ、失敗の記録 (`app_http_errors`) | Portus `HttpServer` |
| WebSocket | `/ws/locations` (位置の配信。接続時に `hello`、30 秒ごとに ping) | Portus の upgrade |
| MQTT ブローカー | 内蔵 (aedes、1883)。OwnTracks が直接 publish する | **Portus に無い。自前で小さく書く** (E1) |
| MQTT 購読 | 本体の中 (`MEMORIA_MQTT_URL` があるとき) と、別プロセス `owntracks-server.ts` | 別プロセスは `memoria-owntracks` で移植済み。本体の中のものも同じ部品を使う |
| MCP | `mcp-server/index.js` (stdio、HTTP で本体を呼ぶ)。設定で本体が子プロセスとして起こす | `memoria-server mcp`。JSON-RPC は手書き (Genius W5 と同じ形) |
| CLI・フック | `code-volume`、`ai-notes:check-notion-transfer`、タスクの Actio への移し替え、git の post-commit、Claude Code / Codex のプロンプト記録 | サブコマンドにする |

### 2.2 常駐処理

| 間隔 | 処理 |
|---|---|
| 1 分ごと | 日記・週報の時刻、天気の雨通知、タスクの通知、AI ハブ、RSS の取得、ブリーフィング、目標の評価、リリース監視、買い物、タスク確認、帰宅・出発、Discord の各通知 |
| 10 分〜1 時間ごと | 本の新刊、鉄道の運行情報、開発量の集計、リポの監視、天気の記録、PC の WiFi からの位置、Steam |
| 数十秒ごと | 使用中アプリの記録 (Windows)、稼働の記録 (heartbeat) |
| 待ち行列 (直列) | 要約・ディグ・辞書・日記・週報・ドメイン・ページ情報・食事の画像・AI 解析 |
| 起動時 | 途中だった要約・食事・日記の入れ直し、駅の一覧の取り込み、場所の名前の解決 |

### 2.3 外とのつながり

| 種類 | 相手 |
|---|---|
| LLM | `claude` / `codex` / `gemini` の CLI、OpenAI 互換 API (Ollama を含む) |
| LUDIARS のサービス | Concordia (起動の委託・転送・LINE の中継)、Actio (タスク)、Tabula (ノート)、Quaestor (支出)、Genius、Revisor、Tendentia、Hora |
| 公開 API | GitHub、Open-Meteo・met.no・OpenWeatherMap・WeatherAPI、Google (Places / Geocoding / Geolocation / Books)、国会図書館・openBD・楽天、HeartRails、P2P 地震情報・気象庁、鉄道の遅延、Steam、LINE、Alexa、Discord |
| ページの取得 | 利用者が保存した URL、RSS、買い物サイト、検索結果 (SSRF 対策つきの取得を通す) |
| OS のコマンド | `netsh` (WiFi)、`powershell` (使用中アプリ・プロセス)、`tshark` (通信の記録)、`gh`、`gcloud` |

## 3. 使える部品と、無いもの

### 3.1 npm の依存の置き換え

| 依存 | 用途 | C++ |
|---|---|---|
| hono・@hono/node-server | HTTP | Portus `http.hpp` |
| better-sqlite3 | DB (FTS5 を使う) | Lapilli `cpp/sqlite` + OS / vcpkg の SQLite |
| ws | 位置の配信・Legatus | Portus `ws.hpp` |
| mqtt | OwnTracks の購読 | Portus `mqtt.hpp` (移植済み) |
| web-push | 通知 | Portus `push.hpp` |
| zod | 入力の検証 | 手書きの検証 (受理条件を同じにして境界のテストを書く) |
| semver | リリース監視 | 自前 (比較だけ) |
| @ludiars/one-shot | `claude -p` の起動とモデルの役割名 | Lapilli `native` の `one_shot` と `process` |
| @ludiars/blackbox | 雨・場所の判定が育つ仕組み | Discutere `native/src/lib/blackbox` (同じものの C++ 版、約 1,900 行) を移す |
| **aedes** | 内蔵の MQTT ブローカー | **無い。** 必要なのは CONNECT / PUBLISH / PING と認証だけなので、Portus の `TcpConn` の上に小さく書く |
| **node-html-parser** | 本文・題名・要約用テキスト、買い物・検索結果の解析 | **無い。** 寛容な HTML の読み取りを `native/server/src/html/` に書く。C2 の一番の難所 |
| **fast-xml-parser** | RSS / Atom・国会図書館 | **無い。** 上限つきの小さな XML 読み取りを書く |
| **discord.js** | Bot (Gateway・REST・スラッシュコマンド・ボタン・音声の出入り) | **無い。** Portus の `wss://` と `fetch` の上に、使う分だけ書く (E4) |
| **ask-sdk-\*** | Alexa の署名の検証と応答 | **無い。** OpenSSL で証明書と署名を確かめる |
| **exifr** | 写真の撮影日時と位置 | **無い。** JPEG / HEIC の Exif の必要な項目だけ読む |
| tar | プラグインの展開 | プラグインの扱い次第 (3.3) |
| tsx・esbuild・typescript | TS の実行・画面の束ね | 要らなくなる |

### 3.2 Genius・Ostiarius から借りられるもの

- Genius `native/src/text` `json`: `Date.parse`・`Number()`・UTF-16 の長さ・V8 の JSON エラーの位置。Portus に入っているもの
  (`text.hpp`) を先に使い、無いものだけ写す
- Genius `native/src/distill`: `claude -p` の呼び出しと JSON の取り出し
- 見比べの型: Genius の `*.node_compat` (同じ入力を Node 版と C++ 版に渡して結果を綴りまで比べる)

### 3.3 そのままの形では移せないもの

- **ユーザーアプリ (プラグイン):** `server/plugins/memoria-plugin` (別リポ、2,531 行) の TS を本体のプロセスで読み込む仕組みで、
  npm のパッケージとして追加・更新もできる。C++ の本体は TS を読めない。いま入っているのは「ふるさと納税」1 つ。
  案: 使っていれば C++ の 1 機能として移し、追加・更新の仕組みは移さない (7 章で聞く)
- **`/api/metrics/memory` の `heapUsed` など:** V8 の値なので意味が無くなる。`rss` は実際の値、ほかは 0 にする (Excubitor が読む)

## 4. Memoria を呼ぶ所

GitHub の公開リポで見つかったもの (2026-12-24)。非公開のリポ (Tabula・Imperativus・Hora など) は見ていない。

| 呼ぶ側 | 経路 |
|---|---|
| Genius | `GET /api/tasks`、`GET /api/diary`・`/:date`、`GET /api/tabula/pages`・`/:id` (`/api/notes` も) |
| Concordia | `/api/tasks`・`/:id` (一覧・作成・更新)、`GET /api/diary/:date`、`POST /api/notes/from-text`、`PUT /api/ai/articles/imports/:key`、`GET /api/rss/digest`、`POST /api/integrations/line/webhook` |
| Actio | `POST /api/notifications` (WebPush と Alexa への配送)、`GET /api/tasks` (移し替えの道具) |
| Legatus・Aedilis | `POST /api/attendance/ingest`、`POST /api/visits/external`、`POST /api/legatus/location-summary` |
| Volputas | `GET /api/external/personality-features` |
| Quaestor | Memoria が Quaestor を読む側 (`/api/spending-logs/sync`) |
| Corpus | `GET /.well-known/corpus-service.json` と、そこに並ぶ経路 |
| Excubitor | `GET /api/health`、`GET /api/metrics/memory` |
| 端末 | Chrome 拡張、スマホの共有 (`/share`・iOS ショートカット)、OwnTracks、git / Claude Code / Codex のフック、MCP |

これらの経路は、応答の見比べを必ず入れる。止める経路があれば、先に呼ぶ側を直す。

## 5. 画面

`app.ts` を写すのではなく、タブごとに C++ が HTML を返す形に作り直す。

- 土台は Portus の `markup.hpp` (ひな形をコンパイル時に検査し、入る場所に合わせてエスケープする)。操作はフォームの送信で行い、
  画面の一部だけの差し替え・地図・グラフ・キャンバスには手書きの JS を使う (Actio の画面と同じ作り)
- 地図 (位置の軌跡)・ワードクラウドの力学配置・活動の棒は、どうしてもブラウザの JS が要る。TS は使わず、素の JS で書く
- API の段の間は、C++ 版も前の画面 (`server/public/`) を配っていた。全部のタブが揃ったので G9 でやめ、`/` は新しい画面へ移す
- 使っていないタブは移さない。どれを残すかを先に K.M. に聞く

- 画面は `/ui/<タブ>` に置く。土台と作り方は [cpp-port-handover.md](cpp-port-handover.md) の「画面を 1 タブ作る」
- 画面の処理は、同じ API の関数を同じプロセスの中で呼ぶ。確かめ方・DB に書く行・積む仕事が、API を直に呼んだときと同じになる

### 5.0 タブの割り振り (G1〜G8)

いまの画面を読んで分けたもの。行は、対応する TS (`app.ts` の中の分を含む) のおおよその数。互いに同じファイルを触らない。
「JS」は、サーバの HTML だけではできず、ブラウザの JS が要る所。

| 段 | 画面 (`/ui/…`) | 主な操作 | 使う API | JS | 行 |
|---|---|---|---|---|---|
| **G1** | 土台、`database/bookmarks`、`notes`、`settings/notices`、語の窓 (`words`) | 一覧・検索・分類・並び・追加・メモと分類の編集・再要約・ワードクラウド・Tabula へ登録・削除・書き出しと取り込み / 編集画面を中に出す / 通知の登録と試し送り | `bookmarks*`・`categories`・`export`・`import`・`wordcloud/:id`・`tabula*`・`push/*`・`stopwords`・`dictionary` | 部分の差し替え (土台)・通知の登録 | 1,900 |
| **G2** | `dig`、`database/dict`、`database/domain`、`clever-search`、`queue` | 調べる・3 段の途中経過・テーマ・結果からの保存・雲をまとめる / 辞書の編集と元へのリンク / ドメインの編集と分類し直し / 全体検索のレポート / 仕事の一覧 | `dig*`・`wordcloud*`・`dictionary*`・`stopwords`・`domains*`・`clever-search*`・`queue/items` | 語の関係の図 (力学配置)・雲の親子の図 | 2,000 |
| **G3** | `diary`、`trends`、`goals` | 月の暦・1 日の詳細・メモ・生成と直しの依頼・週報・さかのぼりの AI ノート / 期間ごとの集計 / 目標の評価とロードマップ | `diary*`・`weekly*`・`activity/events`・`meals/:id/photo`・`weather/snapshot`・`work-sessions`・`locations`・`ai/digest/*`・`trends/*`・`goal-evals`・`public-goals`・`roadmaps` | さかのぼりの AI ノートを 1 日ずつ続けて作る所だけ (`diary.js`)。円グラフは横棒にする | 2,100 |
| **G4** | `worklog/tracks`、`meals`、場所を直す窓、地図の共通の JS | 1 日の軌跡・届いた点をすぐ描く・受け口の鍵・滞在 / 写真と手入力の登録・後から足した品・時刻と場所の直し・解析のやり直し | `locations*`・`tracks/settings`・`maps/config`・`work-sessions`・`wifi/current`・`external/stats`・`meals*` | Google の地図・`/ws/locations`・写真を選んで 1 枚ずつ確かめる・現在地 | 2,300 |
| **G5** | `database/{workplace,apps,endpoints,weather,projects}`、`transit/{search,rides}`、`tasks` | 場所の登録とチェックイン / アプリの分類 / 接続先 / 天気と雨の確かめ・判断の可否 / リポの一覧 / 駅の候補・乗車の記録 / Actio のタスクの一覧・追加・編集・済み・共有・削除 | `work-locations*`・`activity/applications*`・`packet-monitor/{well-known,registered}`・`weather/*`・`blackbox/decisions*`・`repos*`・`transit/*`・`tasks*` | 現在地・駅名の候補・引いて「済み」にする | 2,300 |
| **G6** | `worklog` の残り 14 個、`llm`、`books` | 日ごとの記録を見る・Steam を今すぐ・Gemini の調べものを貼る・支出の同期と助言 / 使用量と契約の残り / 本の登録・新刊・薦め・取り込み | `error-log`・`uptime`・`worklog/*`・`activity/*`・`external-chat/messages`・`spending-logs*`・`dev-throughput*`・`llm-usage*`・`books*` | 無し | 2,400 |
| **G7** | `ai` の 6 個、`rss`、`shopping` | おすすめ・記事・ネタ・助言・更新の監視・トレンド / フィードと記事・採点・まとめ / 店の設定・今日の一覧・いちばん安い品 | `recommendations*`・`visits/bookmark`・`ai/*`・`release-watch/*`・`tendentia/summary`・`rss/*`・`shopping/*` | 無し | 2,000 |
| **G8** | `settings` の残り 7 個、はじめての案内、`userapps` (通信の記録・ふるさと納税) | LLM・鍵・プロフィール・プライバシー・Discord・帰宅と出発・LINE・手引き / 6 枚の案内 / E6・E7 の画面 | `llm/config`・`privacy/settings`・`tracks/settings`・`maps/config*`・`diary/settings`・`activity/settings`・`personality-export/*`・`discord/*`・`home-presence*`・`line/*`・`setup-docs*`・`tutorial/*`・`extension/status`・E6 と E7 の経路 | きっかけの行を足す・消す、通信の記録のすぐ見る | 2,300 + E6・E7 |

- 全部が揃ったので、G9 で `/` を新しい画面へ切り替え、`sw.js`・`manifest.webmanifest`・アイコンを `native/server/ui/site/` へ移した。前の画面の番地の案内は `ui/old_addresses.cpp`
- **作らないもの:** Alexa の設定、Legatus の印と設定、タスクの整理 (`task-triage`) と確認 (`task-review`)、AI 実装の依頼 (前の画面でも休止中)、
  前の画面で開けなくなっていた「アクセス履歴」と「共有の記事を混ぜる」、プラグインの追加と更新。「更新があります」の知らせも、画面を開くたびに新しくなるので要らない

### 5.1 デスクトップ版 (H1)

いまは Electron が Node の本体を子プロセスとして起こし、`http://localhost:5180/` を窓に出している。C++ では、同じ画面を OS に入っている
ブラウザの部品 (WebView) に出す `memoria-desktop` を 1 つ作る。本体の `memoria-server` をそのまま使うので、画面はブラウザ版と 1 つで済む。

| 役目 | Windows | 部品 |
|---|---|---|
| 窓 | Win32 の窓 + WebView2 (Windows 11 に入っている) | WebView2 SDK 1.0.4258.31 (Microsoft、BSD 3 条項。NuGet の公式の配布物、ハッシュを固定、静的なローダー) |
| 常駐の印・メニュー | `Shell_NotifyIcon` | 無し |
| 二重起動の防止・ログイン時の起動 | 名前付き mutex、`HKCU\...\Run` | 無し |
| 画面から呼ぶ口 (`window.memoria`: 自動起動・隠す・終わる・WiFi の名前) | WebView2 の `postMessage`。WiFi は B6 の部品 | 無し |
| 更新 | 自動更新 (electron-updater) はやめ、Excubitor か GitHub Releases の知らせに任せる | 無し |

作ったものの説明は [native/desktop/README.md](../../native/desktop/README.md)。

Mac と Linux は同じ形で WKWebView / WebKitGTK を使えるが、使っている所が見つかるまで作らない。

## 6. 進め方

### 6.1 段

1 段 = 1 PR。行数は対応する TS (テストを除く)。

| 段 | 中身 | 元 | 行 | 終わりの条件 |
|---|---|---|---|---|
| **A0** | 土台: Portus / Lapilli / Lorica を今の版に、C++23、CI (Linux 3 種 + Windows)。`memoria-owntracks` も同じ土台に載せる | PR #3 | — | 既存の C++ のテストが新しい土台で全部通る |
| **A1** | DB: 全部の表を作る・古い DB を今の形へ直す | `db.ts` の `openDb`、各 `schema.ts`、blackbox | 1,600 | Node 版が作った DB と、表・列・索引・既定値が文面まで同じ。途中の版の DB からも同じ形になる |
| **A2** | サーバの骨組み: 設定・起動・停止・見出し・CORS・アクセスログ・失敗の記録・健康確認・静的配信、**見比べの道具** (6.2) | `index.ts`、`error-log/`、`metrics.ts`、`service-version.ts`、`local-request.ts` | 900 | 見比べの道具が CI で動き、移した経路の応答が Node 版と同じ |
| **B1** | 設定と小さな表: 設定・プライバシー・拡張の規則・実装メモ・除外語・通知の購読・在席・外部チャット・目標・ロードマップ・鮮度 | `routes/{config,extension-rules,impl,push,attendance,staleness}`、`lib/privacy`、`goals`、`roadmap` | 1,900 | 応答と DB の行が Node 版と同じ |
| **B2** | ブックマーク: 保存・一覧・編集・HTML・取り込み・書き出し・共有 (要約の依頼は待ち行列に置くだけ) | `routes/{bookmark,misc}`、`lib/{bulk-save,stored-html,fetch-page}`、`shared/public-*`、`url-preview` の一部 | 1,400 | 同上。Chrome 拡張の要求の形をそのまま流す |
| **B3** | 閲覧の記録と傾向 | `routes/visit`、`db.ts` の trends | 1,700 | 同上 |
| **B4** | 活動: 開発・アプリ・ゲーム・稼働・リポの監視 | `routes/{activity,repo}`、`lib/{activity-sampler,app-activity-sampler,steam-*,repo-watch}`、`local/uptime` | 2,300 | 同上。Windows の取得は本社PCで |
| **B5** | 位置: 受信・一覧・圧縮・WebSocket・作業場所 | `routes/{location,workplace}`、`lib/{ws-locations,ingest-auth,wifi-info}`、`db.ts` の gps | 2,000 | 同上。圧縮の結果が Node 版と同じ |
| **B6** | 移動: 乗車の検出・駅・場所の名前・WiFi からの位置 | `routes/transit`、`lib/{transit-*,place-resolver}`、`wifi-location` | 1,400 | 同じ軌跡から同じ乗車を見つける |
| **C1** | LLM の呼び出しと待ち行列 | `llm.ts`、`shared/llm-cli`、`lib/queues`、`queue.ts`、`agent` を除く | 1,600 | 偽の CLI に渡る引数と標準入力が Node 版と同じ |
| **C2** | 本文の取り出し・要約・ページ情報・ドメイン辞書 | `claude.ts`、`page-metadata`、`url-preview`、`domain-catalog`、`routes/domain`、`app-catalog` | 1,000 | 保存した HTML から取り出した本文が Node 版と同じ |
| **C3** | ディグ・ワードクラウド・辞書・おすすめ | `dig*.ts`、`wordcloud`、`recommendations-ai`、`routes/{dig,dict}` | 2,000 | 同じ依頼文を LLM に渡す |
| **C4** | 日記の材料: 1 日の集計・節・GitHub の履歴 | `diary.ts` の前半、`diary/` | 1,300 | 同じ DB から同じ集計 |
| **C5** | 日記・週報の生成と時刻の起動 | `diary.ts` の後半、`lib/scheduler`、`routes/diary` | 1,400 | 3 段の依頼文と保存した行が同じ |
| **C6** | 食事: 写真・Exif・画像の解析・栄養 | `meals.ts`、`routes/meal` | 900 | 同じ写真から同じ日時と位置 |
| **C7** | 天気と blackbox | `weather/`、`lib/weather`、`routes/{weather,blackbox}`、`@ludiars/blackbox` | 3,300 | 同じ予報から同じ判定。2 PR に分ける |
| **C8** | ブリーフィング・鉄道・帰宅と出発 | `briefing/`、`rail-status/`、`home-presence/` | 1,600 | 同じ材料から同じ文面 |
| **C9** | AI ハブ (記事・種・助言・取り込み・外へ出す前の検査) | `ai-hub/`、`routes/ai-hub`、`shared/{redaction,sensitive-content}` | 1,800 | 同上 |
| **C10** | RSS (取得・解析・採点・まとめ)。外の URL を安全に取る部品は B2 で移した | `rss/`、`routes/rss` | 2,000 | 同じフィードから同じ記事。私設アドレスを断る |
| **D1** | タスクを Actio へ取り次ぐ受け口と読み手、作業の委託、通知の受け口 | `tasks/{store,actio}`、`routes/{task,agent,notifications}`、`agent-dispatch`、`concordia-*`、`goals` | 1,200 | Concordia・Genius の要求の形をそのまま流し、偽の Actio に届く要求が Node 版と同じ。整理 (`task-triage`)・確認 (`task-review`) は移さない |
| **D2** | 本 (書誌・新刊・提案・取り込み) | `books/` | 2,840 | 2 PR に分ける |
| **D3** | 買い物 | `shopping/`、`routes/shopping` | 990 | |
| **D4** | 支出 | `spending-log/` | 1,940 | |
| **D5** | リリース監視・開発量・コード量 | `release-watch/`、`dev-throughput/`、`code-volume/` | 2,100 | |
| **D6** | LLM の使用量 | `llm-usage/` | 1,810 | 同じログから同じ金額 |
| **D7** | 全体検索 (FTS5) | `clever-search/` | 870 | |
| **D8** | Tabula・性格の共有・Tendentia | `tabula/`、`personality-export/`、`tendentia-link/` | 950 | |
| **E1** | 内蔵の MQTT ブローカーと本体の中の購読 | `mqtt/`、`owntracks/` | 420 | OwnTracks 相当のクライアントと mosquitto_pub から入る |
| **E2** | WebPush・LINE・LINE の中継 | `push.ts`、`line/`、`line-relay/` | 900 | |
| ~~E3~~ | Alexa | `alexa/`、`routes/alexa` | 780 | 移さない (7 章) |
| **E4** | Discord の接続 (Gateway・REST) | `discord/{client,index,intents,process-guard,http,notifier}` | 500 + 自前の接続 | 偽の Gateway で再接続まで |
| **E5** | Discord の機能 | `discord/` の残り、`routes/discord` | 2,350 | タスクの通知は移さない |
| **E6** | 通信の記録 (tshark) | `routes/packet-monitor`、`lib/packet-*` | 1,550 | 同じ `raw.tsv` から同じ集計。tshark の起動は本社PCで |
| **E7** | ユーザーアプリ: ふるさと納税 (C++ の 1 機能として) | `plugins/`、memoria-plugin | 2,900 | 同じ DB から同じ応答。追加・更新の仕組みは移さない |
| **F1** | MCP・CLI・フック | `mcp-server/`、`scripts/`、`hooks/` | 1,000 | `tools/list` と `tools/call` の応答が同じ |
| **G1** | 画面の土台・ブックマーク・ノート・通知の設定 (5.0) | `public/` | 1,900 | 同じ操作で DB の結果が同じ。画像を並べて見せる |
| **G2〜G8** | 残りのタブ。割り振りは 5.0 | `public/` | 18,000 | 同上。G2〜G8 は同時に進めてよい |
| **G9** | `/` の切り替えと、本物のブラウザでの確かめ | `public/{index.html,sw.js,manifest.webmanifest}` | — | 全部の画面が、Chrome で CSP の違反・例外・はみ出し無しに開く |
| **H1** | デスクトップ版 (5.1) | `desktop/` | 700 | Windows で窓・常駐の印・自動起動が動く (CI は `memoria-desktop --smoke`、見た目は本社PC) |
| **I1** | 切り替え (起動定義・本社PCでの確認・並走) | `excubitor.catalog.yaml` | — | K.M. の返事をもらってから |
| **J1** | Node 版を消す | 全部 | — | 同上 |

A → B の順は動かさない。B2 以降の段は、互いにほとんど触らないので並べて進められる (C1 は C2・C3・C5・C6・C9 の前)。

### 6.2 Node 版との見比べ

テストの無い所が多いので、**Node 版を正解として動かして比べる**のを主にする。

1. **表の形:** Node 版に作らせた DB と C++ 版が作った DB の `sqlite_schema` と `PRAGMA table_info` を比べる
2. **応答:** `native/parity/` の道具が、同じ種の DB を 2 つに複製し、Node 版と C++ 版を起こして同じ要求の並びを流し、
   状態コード・見出し・本文を綴りまで比べる。時刻・乱数・処理時間は、場面ごとに名指しで伏せる
3. **DB:** 流し終わったあとの全表の行を比べる (型も)
4. **外への要求:** 偽の相手を立て、届いた要求 (経路・見出し・本文) を比べる。本物の外部サービスは呼ばない
5. **画面:** `native/parity/browser.mjs` が、全部の画面を本物の Chrome で開く (CI の `browser` の job)
6. **CI:** `parity` ジョブが Node 版の依存を入れて 1〜4 を流す。Node 版を消す前に、応答を固定の正解として書き出し、
   以後はそれと比べる

Node 版の側を変える PR は、移した部分なら同じ PR で C++ 版も直す (直っていなければ `parity` が落ちる)。

### 6.3 作りの決まり

- `native/server/src/<domain>/` に、TS と同じ区切りで置く。`db.ts` は写さず、domain ごとの repository に分ける
- DB の接続は 1 本を鍵で守って使う (Node 版が 1 スレッドで直列に触るのと同じ順になる)。外への要求や LLM を待つ間は鍵を離す
- 外から来る大きさには上限を置く。断る文面は Node 版に合わせる
- 時計・乱数・外への要求は差し替えられるようにする

### 6.4 確かめられないこと

- Windows のビルドは CI で通す。使用中アプリ・WiFi・tshark・`claude` の起動など Windows だけの動きは、本社PCで確かめる
- `memoria-owntracks` の Windows の実機確認も本社PCで行う

## 7. K.M. が決めたこと (2026-12-24)

1. **タスク:** 「1はActio使う」。タスク機能は移さない。残すのは、Concordia・Genius が読む `/api/tasks` を Actio へ取り次ぐ薄い受け口だけ (D1)。
   タスクを材料にする所 (日記・目標の評価・ブリーフィングなど) も Actio から読む
2. **画面:** 「2はそれで」。React も TS も使わず、C++ が HTML を返す
3. **使っているか:** 「Alexa使ってないので削除、買い物今後使うので連携で残し、通信の記録とふるさと納税はつか(っ)てる。LINEはつかうので残し。Legatusは消して良い」、
   買い物について「Memoria に残す」
   - 移さない: Alexa (E3)、Legatus の古い経路 — WebSocket の購読 (`MEMORIA_LEGATUS_WS`)、`/api/legatus/*`、DNS / SNI の記録を送り込む
     `/api/visits/external` と `/stats` (呼ぶのは Legatus だけ)、設定の `legatus_enabled` と手引き
   - 残す: `/api/attendance/ingest`。Aedilis の出席の知らせが、中継 (Legatus か Imperativus) を通って届く。`/api/locations/ingest` も OwnTracks が使う
   - 移す: 買い物 (D3)、通信の記録 (E6)、ふるさと納税 (E7)、LINE (E2)
   - 動いている Node 版のコードは、本番の切り替えまで触らない
4. **デスクトップ版:** 「C++化することで両方作れるからやろうよ」。続ける (5.1)

5. **接続元:** 「絞る。」。C++ 版は全部の経路を、同じ端末・Tailscale・公開用の名前からだけに絞る (`http/same_machine.hpp` の `is_known_source`)

残っている問い: なし。本番の切り替え・本社PCでの確認・Node 版の削除は、その時に聞く。
