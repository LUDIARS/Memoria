# llm-usage — LLM の使用量の API

この PC の Claude Code と Codex の記録を読んで貯めた使用量と、契約の残り。仕組みと数え方は [feature/llm-observatory.md](../feature/llm-observatory.md) にある。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`同じ端末`](common.md#来てよい相手) |
| 使う相手 | `browser` |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (16 本) に従う |

日付は、日本時間の `YYYY-MM-DD`。この文書の口だけは、`2026-02-31` のようなありえない日付を断る。会話の本文、記録のファイルの場所、LLM の番地は、どの応答にも入れない。

### 記録を読む仕事の状態

| `state` | 意味 | 埋まる項目 |
|---|---|---|
| `idle` | 本体が動き始めてから、まだ一度も読んでいない | - |
| `running` | 読んでいる | `startedAt`、`progress` |
| `complete` | 読み終わった | `completedAt`、`result` |
| `failed` | 途中で失敗した | `completedAt`、`error` |

この状態は本体の中だけにあり、再起動で `idle` に戻る。読み終わったファイルの分は DB に残り、次に読むときは変わったファイルだけを読む。

## llm.usage.read

`GET /api/llm-usage`。単発、副作用なし。貯めた使用量を集計して返す。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `from`、`to` | 文字列 | 任意 | `YYYY-MM-DD`、両端を含む。`to` は既定で今日、`from` は既定で `to` の 6 日前 |

| 応答 | 型 | 内容 |
|---|---|---|
| `today`、`total` | [合計](#合計の形) | 今日と、貯めた全部。`from` と `to` に影響されない |
| `daily[]` | 配列 | 新しい順に 90 日。`date` と[合計](#合計の形) |
| `weekly[]` | 配列 | 新しい順に 14 週まで。`week` (`2026-W01`)、`cost_usd`、`tokens`、`contexts`、`sessions` |
| `period` | オブジェクト | `from`、`to`、`summary` (合計)、`by_model[]`、`by_effort[]`、`by_project[]`、`sessions_total`、`sessions_truncated` |
| `sessions[]` | 配列 | 期間の会話を、新しい順に 500 件まで。`provider`、`session_id`、`started_at`、`ended_at`、`subagents`、`models`、`efforts`、`cost_basis`、`projects[]`、`repo_name` (分からなければ `未判定`) と[合計](#合計の形)。子の会話は親の行に入る |
| `inventory[]` | 配列 | 新しい順に 90 日。`date`、`captured_at`、`skills`、`memories`、`genius_cards`、`judgment_logs` (どれも `value` と、前の日との差の `delta`)、`local_llms[]` |
| `sources` | オブジェクト | 読んだファイルの `total`、`failed`、`last_imported_at`。一つも無ければ `failed` と `last_imported_at` は `null` |
| `legacy` | オブジェクト | 前の形の集計の `records`、`date_from`、`date_to`。合計には入れない |
| `methodology` | オブジェクト | 料金表の版 `price_version` と、数え方の説明 |
| `sync` | オブジェクト | [llm.usage.sync.read](#llmusagesyncread) と同じ |

`by_project` の `project_key` が `null` の行は、どのプロジェクトか分からない分。

| エラー | 条件 |
|---|---|
| `400 from must be a YYYY-MM-DD date` / `to must be a YYYY-MM-DD date` | 形が違う、ありえない日付 |
| `400 from must not be after to` | 順が逆 |

| 入力・状況 | 期待結果 |
|---|---|
| query を省く | 今日を含む 7 日 |
| 期間の会話が 501 件 | `sessions` は 500 件、`sessions_truncated` は `true`。`period.summary` は 501 件の合計 |

### 合計の形

`responses` と `contexts` (同じ値)、`sessions`、`families`、`input_tokens`、`cache_read_tokens`、`cache_write_5m_tokens`、`cache_write_1h_tokens`、
`cache_write_unknown_tokens`、`cache_write_tokens`、`output_tokens`、`total_tokens`、`cost_usd` と、その内訳の `cost_input_usd`、`cost_cache_read_usd`、
`cost_cache_write_usd`、`cost_output_usd`、料金の分からない分の `unpriced_responses` と `unpriced_tokens`、`codex_credits`、`codex_uncredited_responses`、
`date_from`、`date_to`、`cache_hit_rate`。

`cost_usd` は公式の定価に直した目安で、料金の分からない分は入らない。`codex_credits` は値が一つも無ければ、`cache_hit_rate` は入力が無ければ、`null` になる。

## llm.usage.remaining.read

`GET /api/llm-usage/remaining`。`ctx` を付けるときは、同じ path の `POST`。副作用なし。契約の残りの推移を Concordia から読む。Memoria には貯めない。

| 項目 | 内容 |
|---|---|
| 答え方 | チェーン。Concordia の応答を最長 8 秒待つ |
| `timeoutMs` | 10000 |
| `durable` | `false` |
| 同時に進める数 | 2 つまで。待ちは持たない。超えたら `CHAIN_BUSY` |

| 要求 (`GET` は query、`POST` は本文) | 型 | 必須 | 値域 |
|---|---|---|---|
| `range` | 文字列 | 任意 | `3m` (90 日)、`1m` (30 日)、`1w`、`1d`、`1h`。既定 `1w` |
| `from` | 整数 | 任意 | 初めの時刻 (epoch の秒)。今より後は不可。既定は、今から `range` だけ前 |

```text
llm-remaining
└─ series      残量の並びを読む
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `series` | - | 必須 | `points:整数` | `concordia-unavailable` (再試行可、`none`)、`invalid-answer` (再試行不可、`none`) | `concordia` の `/v1/cost/limit-timeseries` | 1 秒、上限 8 秒 |

深さは 2、単位は 2。成功の `data` は次の形。`pending` の間は入れない。根の失敗は `child-failed`。

| 応答 | 型 | 内容 |
|---|---|---|
| `range`、`from`、`to`、`now` | 文字列、整数 | 期間と、読んだ時刻 (秒)。`to` は今より後になることがある |
| `points[]` | 配列 | `ts`、`provider`、`plan`、`used5hPct`、`usedWeeklyPct`、`reset5hAt`、`resetWeeklyAt`。`ts` と `provider` のほかは `null` になりうる。使った割合で、残りではない。`ctx` を付けたときの割合は文字列 (`"41.5"`) で、点は全部で 1000 までに間引く (契約ごとの終わりの点は残す) |

| `code` | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `MEMORIA_INVALID_ARGUMENT` | 0 | `range` が違う、`from` が 0 以上の整数でないか、今より後 | 要求を直す |
| `MEMORIA_NOT_CONFIGURED` | 0 | `CONCORDIA_URL` も `MEMORIA_CONCORDIA_URL` も無い、または使えない値 | 環境変数を入れる |
| `CHAIN_BUSY` | 1 | 2 つ動いている | 時間を置いて、同じ要求を出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| Concordia が 1 秒以内に答える | `succeeded` の応答一つ |
| Concordia が遅い | 1 秒で `pending`、終わると push で終端が届く |
| Concordia が落ちている | `series` は `failed`、根は `failed`。ほかの使用量の口は動く |

切り替え: `GET` は、終わるまで答えない。`ctx` の無い `POST` は、口が無いときと同じ `404`。要求の間違いは `400`、Concordia の失敗と設定の不足は `502`、本体が止まるところは `503 stopping` で、`error` に日本語の文が入る。
相手は画面 (`ui/llm_usage/remaining_view.cpp`) だけ。

## llm.usage.sync.read

`GET /api/llm-usage/sync`。単発、副作用なし。[記録を読む仕事の状態](#記録を読む仕事の状態)を返す。

応答は `state`、`startedAt`、`completedAt`、`progress` (`current`、`total` はファイルの数)、`result`、`error`。まだ無い値は `null`。

## llm.usage.sync.start

CLI の記録を読んで、使用量を貯める。

| 項目 | 内容 |
|---|---|
| 目的 | 画面が、今までの記録を読ませ、進み具合を見せる |
| 口 | `POST /api/llm-usage/sync`。チェーン |
| 副作用 | 使用量と、手元の道具の数を書く。記録のファイルは変えない。Genius と手元の LLM を呼ぶ |
| `timeoutMs` | 3600000。今のコードに上限は無いので、新しく決めた値 |
| `durable` | `true`。読み終わったファイルの分は残る |
| 同時に進める数 | 全体で 1 つ。二つ目は[相乗り](common.md#相乗り)する |

要求の項目は無い。初めに読む日数は、環境変数 `MEMORIA_LLM_IMPORT_DAYS` (1〜90、既定 8) で変える。

```text
llm-usage-sync
├─ find-logs                               読むファイルを選ぶ
├─ logs             after find-logs        束をまとめるだけ
│  └─ log-batch     key=b1, b2, …          記録を読んで貯める (64 束まで)
├─ reprice          after logs             古い料金表の分を計算し直す
└─ inventory                               手元の道具を数える。上の後で、下の 3 つを順に
   ├─ local-files                          スキルと記憶のファイル
   ├─ genius-cards                         Genius のカードの数。GENIUS_URL があるときだけ
   └─ local-models                         手元の LLM の一覧。番地を決めてあるときだけ
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `find-logs` | - | 必須 | `sources:整数` | `logs-unreadable` (再試行可、`none`) | 自分 (ファイル) | 上限なし。案は 60 秒 |
| `logs` | `find-logs` | 必須 | なし。子をまとめるだけ | `unit-limit` | 自分 | 子による |
| `log-batch` × 束の数 (64 まで。順に進める) | - | 必須 | `imported:整数, unchanged:整数, failed:整数, responses:整数` | `storage-failed` (再試行可、`partial`) | 自分 (ファイルと DB) | 上限なし。案は、束を合わせて 3000 秒 |
| `reprice` | `logs` | 必須 | `responses:整数` | `storage-failed` (再試行可、`none`) | 自分 (DB) | 上限なし。案は 60 秒 |
| `inventory` | - | 任意 | なし。子をまとめ、数を保存する | `storage-failed` (再試行可、`none`) | 自分 | 子による |
| `local-files` | - | 任意 | `skills:整数, memories:整数` | `files-unreadable` (再試行可、`none`) | 自分 (ファイル) | 上限なし。案は 60 秒 |
| `genius-cards` | - | 任意 | `cards:整数` | `genius-unavailable` (再試行可、`none`) | `genius` の `/api/clone/stats` | 1 秒、上限 5 秒 |
| `local-models` | - | 任意 | `models:整数` | `local-llm-unavailable` (再試行可、`none`) | 手元の LLM の `/models` | 1 秒、上限 5 秒 |

- 深さは 3、単位は最大 72。ファイルは、数を 64 で割った大きさの束に分ける。
- 読めないファイルは束の失敗にせず、`failed` に数える。理由は DB にだけ残す。
- `log-batch` の数は、貯まったものから順に使ってよい。

### 応答とエラー

成功の `data` は `scannedSources`、`importedSources`、`unchangedSources`、`failedSources`、`importedResponses`、`repricedResponses`、`inventoryCaptured`。`inventory` が失敗しても使用量は貯まり、`inventoryCaptured` が `false` になる。
`pending` の間は入れない。拒否の `code` は無い。根の失敗は `child-failed`。

| 入力・状況 | 期待結果 |
|---|---|
| 変わったファイルが無い | `succeeded` の応答一つ |
| ふだんの記録 | 1 秒で `pending`。束が終わるごとに push が届く |
| Genius が落ちている | `genius-cards` は `failed`、根は `succeeded`。使用量は貯まる |
| 読んでいる間にもう一度頼む | 動いている仕事に相乗りする |

| 切り替え | 内容 |
|---|---|
| 今の口 | 同じ path。`202` で [llm.usage.sync.read](#llmusagesyncread) と同じ形をすぐ返す。読んでいる間は、始めずに今の様子を返す |
| 今の相手 | 画面 (`ui/llm_usage/screens.cpp`)。2 秒ごとに [llm.usage.read](#llmusageread) を読み直し、`sync` を見る |
| 変わること | Genius と手元の LLM に届かなかったことが分かる。`ctx` が無ければ DB にだけ残り、数が `null` か空になる |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |
