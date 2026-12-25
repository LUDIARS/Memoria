# config — 設定 API (privacy / LLM / 地図の鍵 / tracks / setup-docs / tutorial)

Memoria の設定を読み書きする口。正本は `native/server/src/settings/` と `llm/routes.cpp`。値は `app_settings` の表に残る。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `同じ端末` |
| 使う相手 | `browser` (画面 `/ui/settings`) |
| `waitMs` | 1000 |

## config.privacy.read

| 項目 | 内容 |
|---|---|
| 目的 | 機能ごとの有効・表示の設定を読む |
| 口 | `GET /api/privacy/settings` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { settings: PrivacySettings }`。

`PrivacySettings` の項目と既定は次のとおり。「変更」が不可の 3 つは、それぞれの口で変える。

| 項目 | 型 | 既定 | 変更 |
|---|---|---|---|
| `tracks_enabled`、`tracks_visible` | 真偽 | true | 可 |
| `meals_enabled`、`meals_visible`、`meals_auto_vision` | 真偽 | true | 可 |
| `tasks_actio_share_enabled` | 真偽 | true | 可 |
| `actio_share_url` | 文字列 | 空 | 可 |
| `tasks_reminder_enabled` | 真偽 | true | 可 |
| `tasks_reminder_hour`、`tasks_reminder_minute` | 整数 | 6、0 | 0〜23、0〜59 |
| `tasks_reminder_nuntius_enabled`、`tasks_reminder_nuntius_url` | 真偽、文字列 | false、空 | 可 |
| `mcp_autostart_enabled` | 真偽 | false | 可 |
| `workplace_geo_enabled` | 真偽 | true | 可 |
| `workplace_auto_share_enabled` | 真偽 | false | 可 |
| `workplace_match_radius_m` | 整数 | 50 | 20〜2000 |
| `workplace_max_speed_kmh` | 数 | 5 | 0〜200。0 は判定なし |
| `bookmarks_auto_summarize`、`page_metadata_auto_fetch`、`domain_catalog_auto_classify`、`diary_auto_generate` | 真偽 | true | 可 |
| `activity_app_sampling_enabled`、`activity_steam_enabled` | 真偽 | false | 可 |
| `weather_enabled`、`weather_rain_alert_enabled` | 真偽 | true | 不可 ([weather.md](weather.md)) |
| `external_share_voluptas_personality_enabled` | 真偽 | false | 不可 ([personality.md](personality.md)) |

| 入力・状況 | 期待結果 |
|---|---|
| 何も設定していない | 全部の項目が既定で返る |

## config.privacy.edit

| 項目 | 内容 |
|---|---|
| 目的 | 設定の一部を変える |
| 口 | `PATCH /api/privacy/settings` |
| 副作用 | `app_settings` を変える。`activity_*` を含むと、記録の採り方をその場で入れ替える |

`PrivacySettings` のうち、変えたい項目だけを送る。

成功は `200 { settings: PrivacySettings }`。数は整数へ切り下げ、範囲の端に寄せる (`workplace_max_speed_kmh` だけは切り下げない)。型の合わない項目と知らない項目は、断らずに無視する。

| 入力・状況 | 期待結果 |
|---|---|
| `{ workplace_match_radius_m: 5 }` | 20 になる |
| `{ weather_enabled: false }` | 変わらない |

## config.llm.read

| 項目 | 内容 |
|---|---|
| 目的 | 仕事ごとの LLM の選び方と、選べる候補を読む |
| 口 | `GET /api/llm/config` |
| 認証と認可 | `鍵 admin`。直接の loopback か、管理用の鍵 |
| 副作用 | なし |

要求の項目は無い。

成功は `200` で、次の項目を返す。

| 項目 | 型 | 内容 |
|---|---|---|
| `config.tasks` | `{ <仕事>: { provider, model } }` | 仕事ごとの選び方。既定は `claude` と空のモデル |
| `config.bins` | `{ claude, gemini, codex }` | 起動するコマンド |
| `config.openai_model`、`gamma_base_url`、`gamma_model`、`git_bash_path` | 文字列 | |
| `config.openai_api_key`、`gamma_api_key` | 文字列 | 鍵があれば `***`、無ければ空。値は返さない |
| `config.openai_api_key_set`、`gamma_api_key_set` | 真偽 | 鍵があるか |
| `config.diary_global_memo`、`config.user_profile` | 文字列、オブジェクト | 日記に添える覚え書きと、本人の情報 (`age`、`sex`、`weight_kg`、`height_cm`、`activity_level`) |
| `tasks`、`providers`、`provider_models`、`provider_default_model` | 配列、オブジェクト | 選べる仕事、LLM、モデル |
| `runtime` | `{ port, data_dir, platform }` | 動いている環境 |

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 403 `admin authorization required` | 0 | 直接の loopback でなく、管理用の鍵も無い | 鍵を付ける |

| 入力・状況 | 期待結果 |
|---|---|
| 鍵を設定した後に読む | `***` だけが返る |

## config.llm.edit

| 項目 | 内容 |
|---|---|
| 目的 | LLM の選び方と鍵を変える |
| 口 | `PATCH /api/llm/config` |
| 認証と認可 | `鍵 admin`。本文は `application/json` だけ |
| 副作用 | `app_settings` を変える。次の LLM の仕事から効く |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `tasks.<仕事>.provider`、`.model` | 文字列か null | 任意 | null で消す。知らない仕事と LLM の名前も、今は確かめずに残す |
| `bins.<名前>` | 文字列か null | 任意 | 起動するコマンド。この端末で動く物を変えるので、管理用の鍵が要る |
| `openai_api_key`、`gamma_api_key` | 文字列か null | 任意 | `***` を送ると今の値を保つ |
| `openai_model`、`gamma_base_url`、`gamma_model`、`git_bash_path` | 文字列か null | 任意 | null で消す |
| `diary_global_memo` | 文字列 | 任意 |  |
| `user_profile` | オブジェクト | 任意 | `age`、`weight_kg`、`height_cm` は数か null。`sex` は `male`、`female`、ほかは空。`activity_level` は `sedentary`、`light`、`moderate`、`active`、`very_active` |

成功は `200 { ok: true }`。変えた後の設定は返さないので、要るときは読み直す。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 403 `admin authorization required` | 0 | 同じ | 同じ |
| 415 `application/json required` | 0 | 本文の種類が違う | `content-type` を直す |

| 入力・状況 | 期待結果 |
|---|---|
| `{ openai_api_key: "***" }` | 鍵は変わらない |
| `{ tasks: { dig: { model: null } } }` | その仕事のモデルが既定に戻る |

## config.maps.read

| 項目 | 内容 |
|---|---|
| 目的 | 地図を描くための鍵を読む |
| 口 | `GET /api/maps/config` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { apiKey, hasKey }`。地図はブラウザが直接読み込むので、鍵そのものを返す。鍵の側で、使える API と参照元を絞っておく。

| 入力・状況 | 期待結果 |
|---|---|
| 鍵が無い | `{ apiKey: "", hasKey: false }` |

## config.maps.edit

| 項目 | 内容 |
|---|---|
| 目的 | 地図の鍵を設定する |
| 口 | `PATCH /api/maps/config` |
| 副作用 | `app_settings` を変える |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `apiKey` | 文字列 | 必須 | 前後の空白を除く。空で消す |

成功は `200 { ok: true }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `apiKey (string) required` | 0 | 文字列でない | 要求を直す |

| 入力・状況 | 期待結果 |
|---|---|
| 空の文字列 | 鍵が消える |

## config.maps.find

| 項目 | 内容 |
|---|---|
| 目的 | この端末の `gcloud` から地図の鍵を探して設定する |
| 口 | `POST /api/maps/config/auto-fetch` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | 見つかった鍵を `app_settings` に残す。`gcloud` の側は変えない |
| `timeoutMs` | 310000。60 秒の `gcloud` を 5 回、順番に待つ |
| `retainMs` | 3600000 |
| `durable` | `true` |
| `cancel` | `cooperative`。動いている `gcloud` を止める |
| 同時に進める数 | 1。超えたら `CHAIN_BUSY` |

### 要求

要求の項目は無い。

### チェーンの形

```text
maps-key-find
├─ tool-check                       gcloud があるか
├─ account       after tool-check   ログインしているか
├─ project       after account      選ばれている project
├─ key-list      after project      鍵の一覧から一つ選ぶ
└─ key-read      after key-list     鍵の値を読んで残す
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `tool-check` | - | 必須 | なし。次へ進む印だけ | `not-installed` (再試行不可) | 自分の子プロセス (`gcloud`) | 2 秒、上限 60 秒 |
| `account` | `tool-check` | 必須 | なし。アカウントの名前は返さない | `not-authenticated` | 自分の子プロセス (`gcloud`) | 2 秒、上限 60 秒 |
| `project` | `account` | 必須 | `project:文字列` | `no-project` | 自分の子プロセス (`gcloud`) | 2 秒、上限 60 秒 |
| `key-list` | `project` | 必須 | `picked:文字列` (鍵の表示名) | `exec-failed` (再試行可)、`no-keys` | 自分の子プロセス (`gcloud`) | 5 秒、上限 60 秒 |
| `key-read` | `key-list` | 必須 | なし | `no-string` | 自分の子プロセス (`gcloud`) | 5 秒、上限 60 秒 |

- 深さは 2。単位の数は 6。
- どれかが失敗したら、後は `skipped` にする。
- 鍵は、地図の API に絞ったもの、絞っていないもの、最初のものの順に選ぶ。

### 応答とエラー

成功の `data` は `project, picked`。鍵の値は、チェーンの記録に残さないように入れない。終わってから [`config.maps.read`](#configmapsread) で読む。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `CHAIN_BUSY` | 1 | 前の検索が終わっていない | 待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| `gcloud` がすぐ答え、全体が 1 秒で終わる | `succeeded` の応答一つ |
| 一覧に 5 秒かかる | 1 秒で `pending`。残りは push で届く |
| `gcloud` にログインしていない | `account` が `not-authenticated` で `failed`、後は `skipped`、根は `failed` |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | `200` で、成功は `{ ok: true, apiKey, project, picked }`、失敗も `{ ok: false, reason, error, project?, picked? }`。終わるまで答えない |
| 今の相手 | `/ui/settings` |
| 変わること | どこで止まったかが、その場で分かる |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## config.tracks.read

| 項目 | 内容 |
|---|---|
| 目的 | 足あとの地図の描き方を読む |
| 口 | `GET /api/tracks/settings` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { decimate_meters, show_polyline }`。既定は 0 と true。

| 入力・状況 | 期待結果 |
|---|---|
| 何も設定していない | `{ decimate_meters: 0, show_polyline: true }` |

## config.tracks.edit

| 項目 | 内容 |
|---|---|
| 目的 | 足あとの地図の描き方を変える |
| 口 | `PATCH /api/tracks/settings` |
| 副作用 | `app_settings` を変える |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `decimate_meters` | 数か、数の文字列 | 任意 | 0〜1000。近い点を間引く距離 |
| `show_polyline` | 真偽 | 任意 | 点を線でつなぐか |

成功は `200 { decimate_meters, show_polyline }`。`show_polyline` を一度も設定していないと、読むときの既定 (true) と違って false を返す。直す。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `decimate_meters must be 0-1000` | 0 | 範囲の外 | 値を直す |

| 入力・状況 | 期待結果 |
|---|---|
| `{ decimate_meters: 5000 }` | 400。何も変わらない |

## config.setup-doc.list

| 項目 | 内容 |
|---|---|
| 目的 | 準備の手順の一覧を読む |
| 口 | `GET /api/setup-docs` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { docs: { key, title }[] }`。中身は本体に入っている。

| 入力・状況 | 期待結果 |
|---|---|
| いつでも | `tailscale`、`cloudflare`、`sharing`、`mcp`、`packetmon` の 5 件 |

## config.setup-doc.read

| 項目 | 内容 |
|---|---|
| 目的 | 準備の手順を一つ読む |
| 口 | `GET /api/setup-docs/{key}` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { key, title, body }` で、`body` は Markdown。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `not found` | 0 | 知らない `key` | 一覧を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| `mcp` | 手順の全文 |

## config.server.read

| 項目 | 内容 |
|---|---|
| 目的 | 拡張機能の設定の案内と、動いているかの確認に使う |
| 口 | `GET /api/server/info` |
| 副作用 | なし |
| 使う相手 | `browser`、`corpus` (`/.well-known/corpus-service.json` が、生死の確認の先として指している) |

要求の項目は無い。

成功は `200 { port, extension_url, data_dir, platform }`。`extension_url` はいつも `http://localhost:<port>`。

| 入力・状況 | 期待結果 |
|---|---|
| 公開用の名前で開いている | `extension_url` は localhost のまま |

## config.tutorial.read

| 項目 | 内容 |
|---|---|
| 目的 | 初めての案内を見せるかを決める |
| 口 | `GET /api/tutorial/status` |
| 副作用 | なし |
| 使う相手 | 今は呼ぶ所が無い |

要求の項目は無い。

成功は `200 { completed, completed_at }`。`completed_at` は ISO 8601 の UTC か null。

| 入力・状況 | 期待結果 |
|---|---|
| 初めて開く | `{ completed: false, completed_at: null }` |

## config.tutorial.complete

| 項目 | 内容 |
|---|---|
| 目的 | 案内を見終えたことを残す |
| 口 | `POST /api/tutorial/complete` |
| 副作用 | 今の時刻を残す |

要求の項目は無い。

成功は `200 { ok: true }`。

| 入力・状況 | 期待結果 |
|---|---|
| 2 回送る | 時刻が新しくなるだけ |

## config.tutorial.reset

| 項目 | 内容 |
|---|---|
| 目的 | 案内をもう一度見せる |
| 口 | `POST /api/tutorial/reset` |
| 副作用 | 残した時刻を消す |

要求の項目は無い。

成功は `200 { ok: true }`。

| 入力・状況 | 期待結果 |
|---|---|
| 消した後に読む | `completed` は false |
