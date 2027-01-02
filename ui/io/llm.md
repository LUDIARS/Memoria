# AI の使用量 (`llm`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

手元の AI の道具を、どれだけ使ったかと、契約の枠の残りです。

開く所: `#llm`

必須パーツ:

- `llm-reading`: 数がいつの物かを確かめ、読み直します。
- `llm-remaining`: 契約の枠があとどれだけ使えるかを見ます。
- `llm-totals`: 今日と、これまでの量を知ります。

## 読む

### `llm.usage`

LLM の使用量と、定価に直した費用の目安。段は `read`。使うパーツ: `llm-method`、`llm-reading`、`llm-tools`、`llm-totals`、`llm-trend`

今の口: `GET /api/llm-usage`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `daily[].cache_hit_rate` | 数 (空あり) | 必ず |
| `daily[].contexts` | 整数 | 必ず |
| `daily[].cost_usd` | 数 | 必ず |
| `daily[].date` | 文字 | 必ず |
| `daily[].sessions` | 整数 | 必ず |
| `daily[].total_tokens` | 整数 | 必ず |
| `inventory[].date` | 文字 | 必ず |
| `inventory[].genius_cards.delta` | 数 (空あり) | 必ず |
| `inventory[].genius_cards.value` | 数 (空あり) | 必ず |
| `inventory[].judgment_logs.delta` | 数 (空あり) | 必ず |
| `inventory[].judgment_logs.value` | 数 (空あり) | 必ず |
| `inventory[].local_llms[].available` | 真偽 | 必ず |
| `inventory[].local_llms[].configuredModel` | 文字 | 必ず |
| `inventory[].local_llms[].models[].id` | 文字 | 必ず |
| `inventory[].memories.delta` | 数 (空あり) | 必ず |
| `inventory[].memories.value` | 数 (空あり) | 必ず |
| `inventory[].skills.delta` | 数 (空あり) | 必ず |
| `inventory[].skills.value` | 数 (空あり) | 必ず |
| `legacy.records` | 整数 | 必ず |
| `methodology.initial_import_days` | 整数 | 必ず |
| `methodology.price_version` | 文字 | 必ず |
| `sources.failed` | 整数 (空あり) | 必ず |
| `sources.last_imported_at` | ISO 8601 の時刻 (空あり) | 必ず |
| `sources.total` | 整数 | 必ず |
| `sync.error` | 文字 (空あり) | 必ず |
| `sync.progress.current` | 整数 | 必ず |
| `sync.progress.total` | 整数 | 必ず |
| `sync.state` | `idle` `running` `complete` `failed` | 必ず |
| `today.cache_hit_rate` | 数 (空あり) | 必ず |
| `today.contexts` | 整数 | 必ず |
| `today.cost_usd` | 数 | 必ず |
| `today.sessions` | 整数 | 必ず |
| `today.total_tokens` | 整数 | 必ず |
| `today.unpriced_responses` | 整数 | 必ず |
| `total.cache_hit_rate` | 数 (空あり) | 必ず |
| `total.contexts` | 整数 | 必ず |
| `total.cost_usd` | 数 | 必ず |
| `total.date_from` | 文字 (空あり) | 必ず |
| `total.date_to` | 文字 (空あり) | 必ず |
| `total.sessions` | 整数 | 必ず |
| `total.total_tokens` | 整数 | 必ず |
| `total.unpriced_responses` | 整数 | 必ず |
| `weekly[].contexts` | 整数 | 必ず |
| `weekly[].cost_usd` | 数 | 必ず |
| `weekly[].sessions` | 整数 | 必ず |
| `weekly[].tokens` | 整数 | 必ず |
| `weekly[].week` | 文字 | 必ず |

1 件も無い時: 「記録を読み直すと、週ごとの数がたまります。」、「記録はまだありません。」、「まだ数えていません。記録を読み直すと数えます。」、「手元の LLM は設定していません。」、「モデルの一覧はありません。」

断り:

- `from must be a YYYY-MM-DD date`: 始めの日を、2026-01-31 の形で入れてください。
- `to must be a YYYY-MM-DD date`: 終わりの日を、2026-01-31 の形で入れてください。
- `from must not be after to`: 始めの日が、終わりの日より後になっています。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

from と to は日本時間の日で、省くと今日までの決まった日数。cache_hit_rate は 0 から 1。会話は新しい 500 件まで。by_model には、1 件を見分ける欄が無い (provider、model、cost_basis の組)。

### `llm.remaining`

契約の枠をどれだけ使ったかの移り変わり。段は `read`。使うパーツ: `llm-remaining`

今の口: `GET /api/llm-usage/remaining`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `range` | `3m` `1m` `1w` `1d` `1h` | 必須 | `{$state.range}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `from` | 時刻 (秒) | 必ず |
| `points` | 並び | 必ず |
| `points[].plan` | 文字 (空あり) | 必ず |
| `points[].provider` | 文字 | 必ず |
| `points[].reset5hAt` | 時刻 (秒) (空あり) | 必ず |
| `points[].resetWeeklyAt` | 時刻 (秒) (空あり) | 必ず |
| `points[].ts` | 時刻 (秒) | 必ず |
| `points[].used5hPct` | 数 (空あり) | 必ず |
| `points[].usedWeeklyPct` | 数 (空あり) | 必ず |
| `to` | 時刻 (秒) | 必ず |

1 件も無い時: 「この期間の記録はありません。」

断り:

- `表示期間は 3m / 1m / 1w / 1d / 1h から選んでください`: 見る長さを選び直してください。
- `Concordia の接続先 (CONCORDIA_URL) が設定されていません`: Concordia の番地が設定されていません。Memoria を動かしている PC の設定を見てください。
- `Concordia の接続先の設定が不正です`: Concordia の番地が正しくありません。Memoria を動かしている PC の設定を見てください。
- `Concordia の残量データの形式が不正です`: Concordia の答えを読めませんでした。少し待ってから、もう一度試してください。
- `Concordia から残量を取得できませんでした`: Concordia につながりません。Concordia が動いているかを確かめてください。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

使った割合 (%) で返る。始まりを秒の整数 (from) でも選べるが、画面からは使わない。点は多いと数万になる。Concordia が失敗を返した時は、番号の入った文になる (決まった語ではない)。

## 行う

### `llm.sync`

手元の記録を読んで、使用量を数え直す。段は `write`。使うパーツ: `llm-reading`

今の口: `POST /api/llm-usage/sync`

渡す物は無い。

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

裏で動く。もう動いていれば、そのまま今の様子を返す。

## 移る先

`#hub-ai`、`#llm-period`、`/ui/llm`
