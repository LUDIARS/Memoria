# activity — 活動の記録の API

この PC でしたことを残す口。コミットや AI への指示 (出来事)、前に出ていたアプリの控え、アプリの辞書、Steam の遊んだ時間を扱う。
表は [data/activity.md](../data/activity.md)、日記での使い方は [feature/diary.md](../feature/diary.md) にある。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`同じ端末`](common.md#来てよい相手)。出来事の 2 つの口だけ [`既知の端末`](common.md#来てよい相手) |
| 使う相手 | `browser` |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (16 本) に従う |

- 1 日の範囲は、この端末の時間帯で決める。
- `date` を省くか、形が `YYYY-MM-DD` でなければ UTC の今日になる。日本では、朝 9 時までは前の日になる。
  [activity.event.list](#activityeventlist) だけは違う。
- 時刻は、特に書かなければ UTC の `YYYY-MM-DD HH:MM:SS`。

## activity.event.record

`POST /api/activity/event`。単発、副作用あり。認証は [`既知の端末`](common.md#来てよい相手)。フックが、コミットと AI への指示を残す。
使う相手は `memoria-hook` と `browser`。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `kind` | 文字列 | 必須 | `git_commit`、`claude_code_prompt`、`gemini_prompt`、`codex_prompt` |
| `occurred_at` | 文字列 | 任意 | 時刻。時差の付いたものは UTC の ISO に直して残す。省くか空なら今の時刻。読めなければ `400 occurred_at must be a time` |
| `source` | 文字列 | 任意 | リポの名前や作業の場所。500 字で切る |
| `ref_id` | 文字列 | 任意 | コミットの番号など。200 字で切る |
| `content` | 文字列 | 任意 | 4000 字で切る |
| `metadata` | オブジェクトか配列 | 任意 | 種類ごとの追加の情報。ほかの型は無視する |

| 応答 | 型 | 内容 |
|---|---|---|
| `ok` | 真偽 | `true` |
| `deduped` | 真偽 | 前に入れたものと同じなら `true` |
| `id` | 整数 | 入れた行の番号。`deduped` が `true` のときは意味を持たない |

`kind` と `ref_id` の組が同じものは一つになるので、`ref_id` を付けた要求は送り直してよい。`ref_id` が無ければ、送るたびに増える。

| エラー | 条件 |
|---|---|
| `400 invalid json` | 本文が JSON でない |
| `400 kind required` / `unknown kind: …` | `kind` が無い、知らない値 |

| 入力・状況 | 期待結果 |
|---|---|
| 同じコミットを 2 回送る | どちらも 200。2 回目は `deduped: true` で、前の内容は変わらない |
| `kind` が `task_done` | `400 unknown kind: task_done`。タスクと Discord の出来事は、本体が中で残す |

## activity.event.list

`GET /api/activity/events`。単発、副作用なし。認証は [`既知の端末`](common.md#来てよい相手)。使う相手は `browser` と `genius`。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `date` | 文字列 | 任意 | `YYYY-MM-DD`。形が違えば `400 invalid date` |
| `kind` | 文字列 | 任意 | 送れる 4 つと、`task_created`、`task_done`、`task_updated`、`discord_message`、`discord_presence`、`discord_voice`、`discord_reaction`。知らない値は無視し、全部を返す |
| `limit` | 整数 | 任意 | `date` があれば既定 100、1 から 1000。無ければ既定 200、最大 1000 |
| `offset` | 整数 | 任意 | `date` があるときだけ使う。既定 0 |

- `date` があれば、応答は `date`、`kind` (絞り込んでいなければ `null`)、`items[]`、`total`、`limit`、`offset`。
- `date` が無ければ、応答は `items[]` だけで、一件に `ingested_at` が加わる。

一件は `id`、`kind`、`occurred_at`、`source`、`ref_id`、`content`、`metadata_json` (文字列) と、それを読んだ `metadata`。
無い値は `null`、読めない `metadata_json` の `metadata` も `null` になる。

`occurred_at` は UTC の ISO で、新しい順に並べる。前の版が書いた行には `+09:00` の付いたものが残っていて、そこだけ実際の順と違うことがある。

| 入力・状況 | 期待結果 |
|---|---|
| 1200 件ある日を `limit=1000` で読む | `items` は 1000 件、`total` は 1200。続きは `offset=1000` |
| `kind=unknown` | 全部の種類が返り、`kind` は `null` |

## activity.app.totals

`GET /api/activity/apps`。単発、副作用なし。1 日にアプリを使った時間を、長い順に 50 件まで返す。使う相手は `browser` と `genius`。

応答は `date` と `items[]`。一件は `process_name`、`total_sec`、`samples`、`last_at`。
`total_sec` は、控えの数に、それぞれの間隔の秒数を掛けて足した値で、使った時間の目安になる。

## activity.app.recent

`GET /api/activity/apps/recent`。単発、副作用なし。アプリの控えを新しい順に返す。
リポの中と、手元にあるほかのサービスの写しには、呼ぶ所が無い。

`limit` は既定 50、1 から 200。応答は `items[]`。一件は `id`、`sampled_at`、`process_name`、`window_title` (無ければ `null`)。

## activity.app.sample

`POST /api/activity/apps/sample-now`。単発、副作用あり。今、前に出ているアプリを 1 件残す。初めて見たアプリなら、裏で分類の仕事を積む。
リポの中と、手元にあるほかのサービスの写しには、呼ぶ所が無い。

- 記録を切っていても残す。1 件は、設定の `app_sample_sec` の秒数を使ったものとして数えるので、押した分だけ時間が増える。
- 応答は、いつも `{ "ok": true }`。前に出ている窓が無いときと、DB に書けなかったときも同じになる。
- Windows では OS に聞くだけで終わる。ほかの OS では `osascript` か `xdotool` と `ps` の子プロセスを待ち、一つに 10 秒まで掛かる。

## activity.game.list

`GET /api/activity/games`。単発、副作用なし。1 日に遊んだゲームを、新しい順に返す。使う相手は `browser` と `genius`。

応答は `date` と `items[]`。

| 項目 | 型 | 内容 |
|---|---|---|
| `source` | 文字列 | `steam` か `app` (辞書で `game` に分けたアプリ) |
| `occurred_at` | 文字列 | その日の最後の控えの時刻 |
| `title` | 文字列 | ゲームの名前。分からなければ `appid:…` かプロセスの名前 |
| `duration_min` | 数 | 遊んだ分。Steam でその日の差が 0 なら、項目ごと無い |
| `detail` | 文字列 | 補足の文 |
| `appid`、`img_icon_url` | 数、文字列か `null` | `steam` のときだけ |

Steam の時間は、その日の最初と最後の控えの差で出す。その日の差が 0 でも、直近 2 週間に遊んでいれば載る。

## activity.work-time.read

`GET /api/activity/work-time`。単発、副作用なし。1 日の、仕事のアプリを使った時間を返す。使う相手は `browser`、`genius`、`corpus`。

| 応答 | 型 | 内容 |
|---|---|---|
| `date` | 文字列 | 数えた日 |
| `work_total_sec`、`work_total_min`、`work_samples` | 数 | 辞書で `work` に分けたアプリの合計。分は四捨五入 |
| `by_kind[]` | 配列 | `kind`、`total_sec`、`samples`。分類の済んだ種類だけ |

分類の済んでいないアプリの時間は、どこにも入らない。

## activity.settings.read

`GET /api/activity/settings`。単発、副作用なし。

| 応答 | 型 | 内容 |
|---|---|---|
| `app_sampling`、`steam_enabled` | 真偽 | アプリと Steam の控えを取るか。既定は `false` |
| `app_sample_sec` | 数 | アプリの控えの間隔 (秒)。既定 30 |
| `steam_interval_min` | 数 | Steam の控えの間隔 (分)。既定 60 |
| `steam_api_key_set` | 真偽 | 鍵があるか。鍵そのものは返さない |
| `steam_id` | 文字列 | 無ければ空 |

## activity.settings.update

`PATCH /api/activity/settings`。単発、副作用あり。来た項目だけを替え、控えの予定を入れ直す。入れた控えは、すぐに 1 回取る。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `app_sampling`、`steam_enabled` | 真偽 | 任意 | - |
| `app_sample_sec` | 数 | 任意 | 5 から 600。外れた数は端に寄せ、小数は切り捨てる |
| `steam_interval_min` | 数 | 任意 | 5 から 1440。同上 |
| `steam_api_key`、`steam_id` | 文字列 | 任意 | 空にすると消える |

型の違う項目は無視する。応答は [activity.settings.read](#activitysettingsread) と同じ。

| 入力・状況 | 期待結果 |
|---|---|
| `{"app_sample_sec":1}` | `app_sample_sec` は 5 |
| `{}` | 何も変わらず、予定も入れ直さない |

## application.list

`GET /api/activity/applications`。単発、副作用なし。アプリの辞書を 1000 件まで返す。分類の済んだものが先で、その中は分類した時刻の新しい順。

応答は `items[]`。一件は [辞書の形](#辞書の形)。

## application.update

`PATCH /api/activity/applications/{processName}`。単発、副作用あり。利用者が、名前、種類、説明を直す。行が無ければ作る。

`{processName}` は、URL の書き方に 2 回直して入れる。1 回だけだと、`%` の入った名前は 500 になるか、別の名前になる。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `name`、`kind`、`description` | 文字列 | 任意 | 省いた項目は変えない。`kind` の値は確かめない |

応答は `application` ([辞書の形](#辞書の形))。項目が一つも無くても、`status` は `done`、`user_edited` は 1 になる。

## application.classify

アプリの種類を、LLM に決めさせる。

| 項目 | 内容 |
|---|---|
| 目的 | 画面が、分類に失敗したアプリや、分類し直したいアプリを調べさせる |
| 口 | `POST /api/activity/applications/{processName}/classify-now`。[チェーン](chain.md)。`{processName}` の書き方は [application.update](#applicationupdate) と同じ |
| 副作用 | 辞書の行を書く。行が無ければ作る。LLM を呼ぶ |
| `timeoutMs` | 70000。LLM 60 秒に、保存の分を足した |
| `durable` | `true` |
| 同時に進める数 | 同じ名前は 1 つで、二つ目は[相乗り](common.md#相乗り)する。全体では 2 つまで。超えたら `CHAIN_BUSY`。初めて見たアプリの自動の分類は、別の列で動くので数えない |

本文は読まない。

```text
application-classify
├─ judge                             種類を決める (LLM)
└─ save         after judge          辞書に書く
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `judge` | - | 必須 | `kind:文字列, name:文字列` | `llm-failed` (再試行可、`none`) | LLM (`app_classify`) | 上限 60 秒 |
| `save` | `judge` | 必須 | なし。根の結果が全体を持つ | `storage-failed` (再試行可、`none`) | 自分 (DB) | 1 秒、上限 5 秒 |

深さは 2、単位は 3。成功の `data` は `application` ([辞書の形](#辞書の形))。

| `code` | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `CHAIN_BUSY` | 1 | 2 つ動いている | 時間を置いて、同じ要求を出し直す |

根の失敗は `child-failed`。辞書の `status` は `error` になり、理由は `error` に残る。

| 入力・状況 | 期待結果 |
|---|---|
| LLM が 1 秒以内に答える | `succeeded` の応答一つ |
| ふだんのとき | 1 秒で `pending`。`save` が終わると push で終端が届く |
| LLM が失敗 | 根は `failed`。辞書の `status` は `error` |
| 利用者が直したアプリ | `succeeded`。`name`、`kind`、`description` は変わらない |

| 切り替え | 内容 |
|---|---|
| 今の口 | `ctx` が無ければ、LLM が終わるまで答えない。成功は 200、LLM の失敗は 502 で、どちらも `application` が入り、失敗には `error` が加わる |
| 今の相手 | 画面 (`ui/apps/screens.cpp`)。初めて見たアプリの自動の分類は、口を通らず列に積む |
| 変わったこと | チェーンでは、待つ間も画面が止まらず、二重に頼んでも一つになる |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |

### 辞書の形

| 項目 | 型 | 内容 |
|---|---|---|
| `process_name` | 文字列 | プロセスの名前。Steam のゲームは `steam:<appid>` |
| `name`、`description`、`icon_url` | 文字列か `null` | - |
| `kind` | 文字列か `null` | `game`、`work`、`browser`、`messaging`、`media`、`creative`、`other` |
| `user_edited` | 0 か 1 | 1 なら、自動の分類は `name`、`kind`、`description` を替えない |
| `status` | 文字列 | 下の表 |
| `error` | 文字列か `null` | 失敗の理由。500 字まで |
| `classified_at` | 文字列か `null` | 最後に書いた時刻 |

| `status` | 意味 |
|---|---|
| `pending` | 分類を待っている。本体が再起動すると列が消え、そのままになる。[分類し直す](#applicationclassify)か[直す](#applicationupdate)と進む |
| `done` | 分類が済んだか、利用者が直した |
| `error` | 分類に失敗した。自動では、やり直さない |

## steam.game.list

`GET /api/activity/steam/recent`。単発、副作用なし。Steam のゲームごとの最後の控えを、直近 2 週間に遊んだ分の多い順に 50 件まで返す。

応答は `items[]`。一件は `appid`、`name`、`playtime_2weeks_min`、`playtime_forever_min`、`img_icon_url`、`sampled_at`。
分の 2 つと `img_icon_url` は `null` のことがある。

## steam.snapshot.take

Steam の遊んだ時間の控えを、今すぐ取る。

| 項目 | 内容 |
|---|---|
| 目的 | 画面が、次の自動の控えを待たずに取らせる |
| 口 | `POST /api/activity/steam/sample-now`。チェーン。Steam の Web API を待つ |
| 副作用 | 控えの行が、ゲームの数だけ増える。続けて、名前の分からないゲームを裏で調べる |
| `timeoutMs` | 20000。Web API 10 秒に、ファイルの読み取りと保存の分を足した |
| `durable` | `true` |
| 同時に進める数 | 1 つで、二つ目は[相乗り](common.md#相乗り)する |

要求の項目は無い。

```text
steam-snapshot
├─ playtimes                         遊んだ時間を読む
│  ├─ web-api                        Steam の Web API。鍵と ID があるときだけ
│  └─ local-files  after web-api     この PC の Steam のファイル。Web API を使わないか、失敗したときだけ
└─ save            after playtimes   控えを書く
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `playtimes` | - | 必須 | `source:文字列, count:整数` | `source-unavailable` (再試行可、`none`) | 自分 | 子による |
| `web-api` | - | 任意 | `count:整数` | `steam-unavailable` (再試行可、`none`) | Steam の Web API | 1 秒、上限 10 秒 |
| `local-files` | `web-api` があれば、それ | 任意 | `count:整数` | `steam-not-found` (再試行不可、`none`) | 自分 (ファイル) | 1 秒、上限 5 秒 |
| `save` | `playtimes` | 必須 | `rows:整数` | `storage-failed` (再試行可、`none`) | 自分 (DB) | 1 秒、上限 5 秒 |

深さは 3、単位は最大 5。`playtimes` は、子のどれかが読めれば `succeeded`、一つも読めなければ `failed` にする。

成功の `data` は `source` (`api` か `vdf`) と `count`。根の失敗は `child-failed`。

| 入力・状況 | 期待結果 |
|---|---|
| Web API が 1 秒以内に答える | `succeeded` の応答一つ。`source` は `api` |
| Web API が遅い | 1 秒で `pending`。`save` が終わると push で終端が届く |
| Web API が失敗し、ファイルがある | `web-api` は `failed`、根は `succeeded`。`source` は `vdf` |
| どちらも読めない | 根は `failed`。控えは増えない |

| 切り替え | 内容 |
|---|---|
| `ctx` が無いとき | 終わるまで答えない。`{ source, count, error? }` を、失敗も含めて 200 で返す。どちらも読めなければ `source` は `none`。Web API が失敗してファイルで済んだときは、`error` が無い |
| 今の相手 | 画面 (`ui/worklog/app_usage_view.cpp`)。決まった間隔の控えは、口を通らない |
| 変わること | DB に書けなかったことが、`save` の失敗で分かる。`ctx` が無ければ、`count` が 0 になり、`error` に理由が入る |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |

## steam.name.resolve

名前の分からないゲームを、Steam のストアで調べる。

| 項目 | 内容 |
|---|---|
| 目的 | 画面が、`appid:…` と出ているゲームの名前を引かせる |
| 口 | `POST /api/activity/steam/resolve-now`。チェーン。1 回に 30 件まで |
| 副作用 | 名前の控えと、控えの行の名前を書く。分かったゲームは、アプリの辞書にも載せる |
| `timeoutMs` | 340000。1 件 10 秒と間の 0.6 秒を 30 件分に、保存の分を足した |
| `durable` | `true` |
| 同時に進める数 | 1 つで、二つ目は[相乗り](common.md#相乗り)する。控えの後に裏で動くものも同じ 1 つに数える |

要求の項目は無い。ストアに続けて聞かないように、束は順に進める。

```text
steam-names
└─ batch × 10 件ごとの束の数 (上限 3)   after 前の batch
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `batch` (`key` は束の番号) | 前の `batch` | 任意 | `resolved:整数, notFound:整数, errors:整数` | `store-unavailable` (再試行可、`none`)。束の全部が失敗したとき | Steam のストアの API | 10 秒、上限 106 秒 |

深さは 2、単位は最大 4。成功の `data` は `resolved`、`notFound`、`errors` の合計。

| 入力・状況 | 期待結果 |
|---|---|
| 調べるものが無い | `succeeded` の応答一つ。3 つとも 0 |
| 25 件ある | 1 秒で `pending`。束が終わるごとに push が届く |
| 1 件だけ失敗 | その束は `succeeded` で `errors` が 1。根も `succeeded` |

ストアに無かったものは、7 日の間は聞き直さない。

| 切り替え | 内容 |
|---|---|
| `ctx` が無いとき | 全部終わるまで答えない。`{ resolved, notFound, errors }` を 200 で返す |
| 今の相手 | 画面 (`ui/worklog/app_usage_view.cpp`)。控えを取った後の分は、口を通らず裏で動く |
| 変わること | 待つ間、要求の糸を使わない。裏のものが動いていれば、そこへ相乗りする |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |
