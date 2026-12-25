# diary — 日記と週報の API

日記は 1 日に 1 行、週報は 1 週に 1 行。仕組みは [feature/diary.md](../feature/diary.md) と [feature/weekly.md](../feature/weekly.md)、
表は [data/diary.md](../data/diary.md) にある。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`既知の端末`](common.md#来てよい相手) |
| 使う相手 | `browser` |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (16 本) に従う |

`date` と `weekStart` は `YYYY-MM-DD`。形が違えば、日記の口は `400 invalid date`、週報の口は `400 invalid week_start`。
下の表の「エラー」には、これと [common.md](common.md#エラー) のものを繰り返さない。

### 状態

日記の `status` は、最後に書いた仕事が決める。週報も同じ値を使う。

| `status` | 意味 | 埋まる項目 |
|---|---|---|
| `absent` | 行が無い。DB には無く、応答だけに出る | `date` (週報は週の範囲) |
| `pending` | 作っている途中か、メモだけを書いた | 終わった段の分 |
| `done` | できた | `summary`。日記は `highlights` と `work_content` も |
| `error` | 途中で失敗した | `error` (日記は頭に `[work]` か `[highlights]` が付く) |

| 現在状態 | 操作・事前条件 | 処理と副作用 | 遷移先 | 応答・エラー | 再実行・復旧 |
|---|---|---|---|---|---|
| どれでも | [作る](#diarydaygenerate) | 列に積む。始まると行が `pending` になる | `pending` → `done` か `error` | `queued: true` | 可。重ねると、もう一度作る |
| `absent` | [メモを書く](#diarydayupdate) | 行を作り、メモを入れる | `pending` | 行 | 可。同じ値になる |
| `pending`、`done`、`error` | メモを書く | メモを替え、`error` の文を消す | 変更なし | 行 | 可 |
| どれでも | [消す](#diarydaydelete) | 行、集計のファイル、その日の外部節を消す | `absent` | `ok: true` | 可。無くても `ok` |
| `pending` | 本体が再起動 | 直近 14 日の日記は、初めの段から積み直す。`improve` は失われる。メモだけの日は積まない。週報も積み直す | `done` か `error` | - | 可 |

作る仕事が動いている間に消すと、次の段が行を作り直す。

## diary.month.list

`GET /api/diary`。単発、副作用なし。ひと月の日記を、日付の順に返す。使う相手は `browser` と `genius` (`month`、`items[].date`、`updated_at` を読む)。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `month` | 文字列 | 任意 | `YYYY-MM`。省くか形が違えば今月 |

| 応答 | 型 | 内容 |
|---|---|---|
| `month`、`start`、`end` | 文字列 | 月と、その初めと終わりの日 |
| `items[]` | 配列 | `date`、`status`、`summary`、`notes`、`work_content`、`work_minutes`、`updated_at`。まだ無い値は `null` |

| 入力・状況 | 期待結果 |
|---|---|
| `month=2026-02` | `start` は `2026-02-01`、`end` は `2026-02-28` |
| `month=2026` | 今月を返す |

## diary.day.read

`GET /api/diary/{date}`。単発、副作用なし。1 日分の日記と、今の時点の集計を返す。使う相手は `browser` と `genius`。

| 応答 | 型 | 内容 |
|---|---|---|
| `date`、`status` | 文字列 | [状態](#状態) |
| `summary`、`work_content`、`highlights`、`notes`、`error` | 文字列か `null` | 日記の文。行が無ければ項目ごと無い |
| `work_minutes` | 数か `null` | 作業時間 (分) |
| `github_commits` | オブジェクトか `null` | `commits[]` と `fetched_at`。取れなかったリポは `errors[]`、全部だめなら `error` だけ |
| `live_metrics` | オブジェクト | 今の集計。一覧の項目は初めの 10 件までで、全部は次の 2 つの口で読む |

書いたときの集計 (`metrics`) は返さない。行が無くても 200 で、`status` が `absent` になる。

| 入力・状況 | 期待結果 |
|---|---|
| 日記の無い日 | `status: absent` と `live_metrics` |
| `date=today` | `400 invalid date` |

## diary.day.bookmarks

`GET /api/diary/{date}/bookmarks`。単発、副作用なし。その日に保存した、または開いたブックマークを頁に分けて返す。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `kind` | 文字列 | 任意 | `accessed` なら開いたもの。ほかは保存したもの |
| `limit` | 数 | 任意 | 既定 20、最大 200 |
| `offset` | 数 | 任意 | 0 以上。既定 0 |

応答は `items[]`、`total`、`offset`、`limit`。保存したものは `id`、`url`、`title`、`summary`、`created_at`、
開いたものは `id`、`url`、`title`、`first_accessed_at`、`last_accessed_at`、`access_count` を持つ。

| 入力・状況 | 期待結果 |
|---|---|
| 25 件ある日に `offset=20` | `items` は 5 件、`total` は 25 |

## diary.day.digs

`GET /api/diary/{date}/digs`。単発、副作用なし。その日に始めた調査を頁に分けて返す。`limit` と `offset` は
[diary.day.bookmarks](#diarydaybookmarks) と同じ。

応答は `items[]`、`total`、`offset`、`limit`。一件は `id`、`query`、`status`、`created_at`、`summary` (600 字まで)、
`source_count`、`sources[]` (8 件まで。`url`、`title`、`snippet` は 200 字まで)。

| 入力・状況 | 期待結果 |
|---|---|
| 調査の無い日 | `items` は空、`total` は 0 |

## diary.day.generate

1 日分の日記を作る、または作り直す。

| 項目 | 内容 |
|---|---|
| 目的 | 画面が、その日の記録から日記を作らせ、出来た段から見せる |
| 口 | `POST /api/diary/{date}/generate`。[チェーン](chain.md) |
| 副作用 | その日の行と、集計のファイルを書き替える。終わると端末へ通知を送る。GitHub と LLM を呼ぶ |
| `timeoutMs` | 5200000。1 日分の 1300 秒 (取得 60 秒、LLM 600 秒 × 2、集計と保存) に、前の 3 つを待つ分を足した |
| `durable` | `true`。再起動するとチェーンは `interrupted` で終わり、日記は新しい仕事として初めから作り直す |
| `cancel` | LLM と GitHub を待つのをやめる。前に書き上がっていた日記はそのまま読める。初めて作る日は `error` になり、理由は「作成を取り消しました」 |
| 同時に進める数 | 同じ日は 1 つで、二つ目は[相乗り](common.md#相乗り)する。全体では 1 つずつ動かし、待ちは 3 つまで。超えたら `CHAIN_BUSY` |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `date` (path) | 文字列 | 必須 | `YYYY-MM-DD` |
| `improve` | 文字列 | 任意 | この 1 回だけの指示。LLM への文に足す |

### チェーンの形

```text
diary-day
├─ materials                         材料を集める
│  ├─ day-metrics                    1 日の集計      ┐ 並列
│  └─ github-commits                 commit の取得   ┘
├─ work          after materials     作業内容を書く (LLM)
└─ highlights    after work          見どころを書き、日記を閉じる (LLM)
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `materials` | - | 必須 | なし。子をまとめるだけ | `child-failed` | 自分 | 子による |
| `day-metrics` | - | 必須 | `events:整数, bookmarks:整数, digs:整数` | `storage-failed` (再試行可、`none`) | 自分 (DB) | 1 秒、上限 5 秒 |
| `github-commits` | - | 任意 | `commits:整数, failedRepos:文字列[]` | `github-unavailable` (再試行可、`none`) | GitHub の API | 数秒、上限 60 秒 |
| `work` | `materials` | 必須 | `workContent:文字列, workMinutes:数` | `llm-failed` (再試行可、`none`) | LLM (`diary_work`) | 上限 600 秒 |
| `highlights` | `work` | 必須 | `summary:文字列, highlights:文字列` | `llm-failed` (再試行可、`none`) | LLM (`diary_highlights`) | 上限 600 秒 |

- 深さは 3、単位は最大 6。目安の時間はコードにある上限で、計った値ではない。
- GitHub の利用者名が無ければ、`github-commits` は 0 件で `succeeded` にする。`workMinutes` は整数で、分からなければ `null`。
- 失敗しても、並列の兄弟は止めない。`work` が失敗したら `highlights` は `skipped` になる。
- `work` の結果は、その時点で日記に保存されている。続きが失敗しても残る。

### 応答とエラー

成功の `data` は `date`、`summary`、`highlights`、`workContent`、`workMinutes`。`pending` の間は入れない。

| `code` | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `MEMORIA_INVALID_ARGUMENT` | 0 | `date` の形が違う | 要求を直す |
| `CHAIN_BUSY` | 1 | 待ちが 3 つを超えた | 時間を置いて、同じ要求を出し直す |

根の失敗は `child-failed`。日記の `status` は `error` になり、理由は `error` に残る。

| 入力・状況 | 期待結果 |
|---|---|
| 記録が少なく、LLM が 1 秒以内に答える | `succeeded` の応答一つ |
| ふだんの日 | 1 秒で `pending`。`materials` の結果が先に届き、`work`、`highlights` の順に push が届く |
| GitHub が落ちている | `github-commits` は `failed`、根は `succeeded`。日記は commit 無しで書かれる |
| `work` の LLM が失敗 | `highlights` は `skipped`、根は `failed`。日記の `status` は `error` |
| 同じ日にもう一度頼む | 新しく積まず、動いている仕事に相乗りする |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 同じ path。`{ "queued": true, "queue_depth": n }` をすぐ返す。`queue_depth` は、列にある日記の数 (この日記を含む) |
| 今の相手 | 画面 (`ui/diary/screens.cpp`)。3 秒ごとに画面を読み直して `status` を見る。毎日 0 時の自動作成は、口を通らず列に積む |
| 変わったこと | チェーンで頼むと、段ごとの結果と失敗が届き、二重に頼んでも一つになる。どちらの頼み方でも、集計と commit の取得が並列になった。今の口で二度頼むと、これまでどおり二度作る |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |

## diary.day.update

`PATCH /api/diary/{date}`。単発、副作用あり。利用者のメモを置き換える。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `notes` | 文字列 | 任意 | メモの全体。空にすると消える。文字列でなければ何も変えない |

応答は書いた後の行の全部 (`metrics` と `github_commits` も入る)。行が無く `notes` も無ければ、本文は `null`。

- メモだけを書いた日は、行が `pending` で作られる。直近 14 日のうちに本体が再起動すると、この日の日記が自動で作られる。
- 外のサービスは、この口でなく [外部節](#diarysectionput) を使う。この口は、利用者のメモを丸ごと置き換える。

| 入力・状況 | 期待結果 |
|---|---|
| 行の無い日に `{"notes":"a"}` | 行ができ、`status` は `pending` |
| `{"notes":1}` | 変わらない |

## diary.day.delete

`DELETE /api/diary/{date}`。単発、副作用あり。日記の行、集計のファイル、その日の外部節を消す。元の記録は消えない。

応答は `{ "ok": true }`。無い日でも、`date` の形が違っても `ok` になる。同じ要求を重ねてよい。

## diary.section.list

`GET /api/diary/{date}/sections`。単発、副作用なし。その日の外部節を、作った順に返す。

応答は `date` と `items[]`。一件は [外部節の形](#外部節の形)。

## diary.section.read

`GET /api/diary/{date}/sections/{source}`。単発、副作用なし。

| エラー | 条件 |
|---|---|
| `400 invalid source` | `source` の形が違う |
| `404 not found` | 節が無い |

## diary.section.put

`PUT /api/diary/{date}/sections/{source}`。単発、副作用あり。ほかのサービスが、その日のまとめを日記に置く。

| 項目 | 内容 |
|---|---|
| 認証と認可 | [`同じ端末`](common.md#来てよい相手) で、よそのページから来ていないもの。違えば `403 local_only` |
| 使う相手 | `concordia` (`source` は `concordia-daily-goal`) |
| 版 | `date` と `source` の組に一つ。同じ要求を重ねても一つになる。送り直してよい |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `title` | 文字列 | 必須 | 1〜200 字 (UTF-16 の数)。空白だけは不可 |
| `markdown` | 文字列 | 必須 | 空白だけは不可。UTF-8 で 200 KiB まで |

応答は書いた後の [外部節](#外部節の形)。日記の行は、作らず、変えない。

| エラー | 条件 |
|---|---|
| `400 invalid source` | `source` の形が違う |
| `400 title is required` / `title exceeds 200 chars` | `title` が無い、長い |
| `400 markdown is required` / `markdown exceeds 200KB` | `markdown` が無い、大きい |

| 入力・状況 | 期待結果 |
|---|---|
| 同じ内容を 2 回送る | どちらも 200。節は一つで、`updated_at` だけが進む |
| 日記の無い日に送る | 200。`diary.day.read` は `absent` のまま |
| Tailscale の別の端末から送る | `403 local_only` |

## diary.section.delete

`DELETE /api/diary/{date}/sections/{source}`。単発、副作用あり。認証は [diary.section.put](#diarysectionput) と同じ。
使う相手は `browser`。応答は `{ "ok": true }`、無ければ `404 not found`。

### 外部節の形

`date`、`source`、`title`、`markdown`、`created_at`、`updated_at`。`source` は `[a-z0-9-]{1,64}`。

## diary.settings.read

`GET /api/diary/settings`。単発、副作用なし。日記が使う GitHub の設定を返す。

| 応答 | 型 | 内容 |
|---|---|---|
| `github_user` | 文字列 | 保存した値。無ければ環境変数 `MEMORIA_GH_USER`、それも無ければ空 |
| `github_repos` | 文字列の配列 | 見ているリポ (`/api/repos`) の `owner/name`。ここでは変えられない |
| `github_token_set` | 真偽 | 鍵があるか。鍵そのものは返さない |

## diary.settings.update

`POST /api/diary/settings`。単発、副作用あり。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `github_user` | 文字列 | 任意 | 空にすると消え、環境変数に戻る |
| `github_token` | 文字列 | 任意 | 同上 |

文字列でない項目と、省いた項目は変えない。応答は `{ "ok": true }`。

## diary.github.test

`POST /api/diary/test-github`。副作用なし。保存した鍵で GitHub を呼び、通るかと、通らない理由の見立てを返す。

| 項目 | 内容 |
|---|---|
| 答え方 | [チェーン](chain.md)。GitHub へ最大 3 つを並べて問い合わせ、最長 60 秒待つ |
| `timeoutMs` | 60000 |
| `durable` | `false` |

```text
github-token-check
├─ self             /user            ┐
├─ rate-limit       /rate_limit      │ 並列
└─ public-profile   /users/{名前}    ┘ 利用者名があるときだけ
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `self`、`rate-limit`、`public-profile` | - | 任意 | `status:整数, ok:真偽` | `github-unavailable` (再試行可、`none`) | GitHub の API | 1 秒、上限 60 秒 |

深さは 2、単位は最大 4。成功の `data` は今の応答と同じ項目を持つ。

| 応答 | 型 | 内容 |
|---|---|---|
| `ok` | 真偽 | 鍵が通ったか。鍵が無ければ `false` と `error: "no token saved"` だけ |
| `login`、`scopes` | 文字列 | 通ったとき |
| `status`、`hint` | 整数、文字列 | 通らなかったとき。`hint` は日本語の見立て |
| `token_format` | オブジェクト | `classic`、`fine_grained`、`length` |
| `probes[]` | 配列 | `name`、`url`、`status`、`ok`、`body` (失敗のとき 200 字まで)、届かなければ `error` |

| 入力・状況 | 期待結果 |
|---|---|
| 3 つとも 1 秒以内に答える | `succeeded` の応答一つ |
| GitHub が遅い | 1 秒で `pending`、終わった問い合わせから届く |
| `/user` だけが 401 | 根は `succeeded`。`ok: false` と `hint` |

切り替え: `ctx` が無ければ、終わるまで答えない。GitHub が断っても 200 で返す。相手は画面 (`ui/settings/connection_screens.cpp`) だけ。

## weekly.month.list

`GET /api/weekly`。単発、副作用なし。`month` は [diary.month.list](#diarymonthlist) と同じ。月は、週の月曜の日付で決まる。

応答は `month` と `items[]`。一件は `week_start`、`week_end`、`week_in_month`、`status`、`summary`、`updated_at`。

## weekly.report.read

`GET /api/weekly/{weekStart}`。単発、副作用なし。

応答は `week_start`、`week_end`、`month`、`week_in_month`、`status`、`summary`、`error`、`created_at`、`updated_at` と、
`github_summary_json` を読んだ `github_summary`。無ければ、渡した日を含む週の範囲と `status: absent` を 200 で返す。

行を探すときは、渡した日付をそのまま使う。月曜でない日を渡すと、その週の週報があっても `absent` になる。

## weekly.report.generate

1 週分の週報を作る、または作り直す。

| 項目 | 内容 |
|---|---|
| 目的 | 画面が、1 週間の日記と記録から週報を作らせる |
| 口 | `POST /api/weekly/{weekStart}/generate`。[チェーン](chain.md)。渡した日を含む週 (月曜から) になる |
| 副作用 | その週の行を書き替える。GitHub と LLM を呼ぶ |
| `timeoutMs` | 1720000。1 週分の 430 秒 (取得 60 秒、LLM 360 秒、集計と保存) に、前の 3 つを待つ分を足した |
| `durable` | `true`。再起動と取り消しは、[diary.day.generate](#diarydaygenerate) と同じ |
| 同時に進める数 | 同じ週は 1 つで、二つ目は[相乗り](common.md#相乗り)する。全体では 1 つずつ動かし、待ちは 3 つまで。超えたら `CHAIN_BUSY` |

要求は path の `weekStart` だけ。本文は読まない。

```text
weekly-report
├─ materials                         材料を集める
│  ├─ week-totals                    日記と件数     ┐ 並列
│  └─ github-commits                 commit の取得  ┘
└─ narrative     after materials     週のまとめを書く (LLM)
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `materials` | - | 必須 | なし。子をまとめるだけ | `child-failed` | 自分 | 子による |
| `week-totals` | - | 必須 | `days:整数, workMinutes:数, bookmarks:整数, visits:整数` | `storage-failed` (再試行可、`none`) | 自分 (DB) | 1 秒、上限 5 秒 |
| `github-commits` | - | 任意 | `commits:整数` | `github-unavailable` (再試行可、`none`) | GitHub の API | 数秒、上限 60 秒 |
| `narrative` | `materials` | 必須 | `summary:文字列` | `llm-failed` (再試行可、`none`) | LLM (`diary_weekly`) | 上限 360 秒 |

深さは 3、単位は最大 5。成功の `data` は `weekStart`、`weekEnd`、`summary`。拒否の `code` は
[diary.day.generate](#diarydaygenerate) と同じ。

| 入力・状況 | 期待結果 |
|---|---|
| LLM が 1 秒以内に答える | `succeeded` の応答一つ |
| ふだんの週 | 1 秒で `pending`。`narrative` が終わると push で終端が届く |
| GitHub に届かない | `github-commits` は `failed`、根は `succeeded`。週報は commit 無しで書かれる |

| 切り替え | 内容 |
|---|---|
| 今の口 | 同じ path。`{ "queued": true, "week_start", "week_end" }` をすぐ返す |
| 今の相手 | 画面。3 秒ごとに読み直す。毎週日曜 23 時の自動作成は、口を通らない |
| 変わったこと | どちらの頼み方でも、GitHub に届かないときは、断り書きを付けて commit 無しの週報を作る。前は `error` になった |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |

## weekly.report.delete

`DELETE /api/weekly/{weekStart}`。単発、副作用あり。渡した日付の行を消す。応答は `{ "ok": true }`。無くても `ok` になる。
