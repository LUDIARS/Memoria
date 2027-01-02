# 消費傾向 (`spending`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

何にお金を使っているかを、まとめて見ます。

開く所: `#spending`

受け取る値 (`#spending?名前=値`): `currency`

必須パーツ:

- `spending-trend`: 使い過ぎている物と、毎月の支払いに気付くためです。

## 読む

### `spending.analyze`

支出の傾向。段は `read`。使うパーツ: `spending-trend`

今の口: `GET /api/spending-logs/analytics`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `currency` | 文字、8 文字まで | 任意 | `{$props.currency}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `analytics.by_payment[].amount` | 数 | 必ず |
| `analytics.by_payment[].count` | 整数 | 必ず |
| `analytics.by_payment[].key` | 文字 | 必ず |
| `analytics.by_payment[].label` | 文字 | 必ず |
| `analytics.by_place[].amount` | 数 | 必ず |
| `analytics.by_place[].count` | 整数 | 必ず |
| `analytics.by_place[].key` | 文字 | 必ず |
| `analytics.by_place[].label` | 文字 | 必ず |
| `analytics.by_purchase_category` | 並び | 必ず |
| `analytics.by_purchase_category[].amount` | 数 | 必ず |
| `analytics.by_purchase_category[].count` | 整数 | 必ず |
| `analytics.by_purchase_category[].key` | 文字 | 必ず |
| `analytics.by_purchase_category[].label` | 文字 | 必ず |
| `analytics.currency` | 文字 | 必ず |
| `analytics.daily_average` | 数 | 必ず |
| `analytics.date_from` | 文字 | 必ず |
| `analytics.date_to` | 文字 | 必ず |
| `analytics.month_over_month.delta_amount` | 数 | 無い時がある |
| `analytics.monthly_totals[].amount` | 数 | 必ず |
| `analytics.monthly_totals[].count` | 整数 | 必ず |
| `analytics.monthly_totals[].month` | 文字 | 必ず |
| `analytics.outliers[].amount` | 数 | 必ず |
| `analytics.outliers[].date` | 文字 | 必ず |
| `analytics.outliers[].id` | 文字 | 必ず |
| `analytics.outliers[].median_of_category` | 数 | 必ず |
| `analytics.outliers[].place_name` | 文字 (空あり) | 無い時がある |
| `analytics.record_count` | 整数 | 必ず |
| `analytics.recurring_charges[].amount` | 数 | 必ず |
| `analytics.recurring_charges[].months` | 文字の並び | 必ず |
| `analytics.recurring_charges[].place_name` | 文字 | 必ず |
| `analytics.total_amount` | 数 | 必ず |
| `currencies` | 文字の並び | 必ず |

1 件も無い時: 「ありません。」、「見つかっていません。」

断り:

- `date_from must be on or before date_to`: 始めの日が、終わりの日より後になっています。

期間を渡さなければ、今日までの 30 日。通貨を渡さなければ、件数のいちばん多い通貨。share は 0 から 1。期間や語の形が違う時、口は、見つかった所の並びを JSON の文にして断りの語に入れる。言い換え表に書けない。

### `spending-advice.list`

手元の LLM が作った助言と、渡すことへの同意。段は `read`。使うパーツ: `spending-advice`

今の口: `GET /api/spending-logs/advice`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `reports[].advice_markdown` | 文字 | 必ず |
| `reports[].currency` | 文字 | 必ず |
| `reports[].date_from` | 文字 | 必ず |
| `reports[].date_to` | 文字 | 必ず |
| `reports[].generated_at` | ISO 8601 の時刻 | 必ず |
| `reports[].id` | 整数 | 必ず |
| `reports[].model` | 文字 | 必ず |
| `reports[].provider_label` | 文字 | 必ず |
| `reports[].record_count` | 整数 | 必ず |
| `settings.base_url` | 文字 | 必ず |
| `settings.consent` | 真偽 | 必ず |
| `settings.model` | 文字 | 必ず |

1 件も無い時: 「まだ助言はありません。」

助言は新しい順。

## 行う

### `spending.fetch`

選んだ期間の支出を、Quaestor の物に入れ替える。段は `write`。行う前に確かめる。使うパーツ: `spending-fetch`

今の口: `POST /api/spending-logs/sync`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date_from` | 文字 | 任意 | 入力欄「はじめの日」 |
| `date_to` | 文字 | 任意 | 入力欄「おわりの日」 |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `date_from` | 文字 | 必ず |
| `date_to` | 文字 | 必ず |
| `inserted_or_updated` | 整数 | 必ず |
| `removed` | 整数 | 必ず |

断り:

- `invalid JSON body`: 送った中身を読めませんでした。画面を開き直してください。
- `date_from must be on or before date_to`: 始めの日が、終わりの日より後になっています。
- `date range must not exceed 366 days`: 期間は、366 日までにしてください。
- `QUAESTOR_URL is not configured by Excubitor`: Quaestor の番地が設定されていません。Memoria を動かしている PC の設定を見てください。
- `Quaestor returned a different date range`: Quaestor が、頼んだ期間と違う記録を返しました。取り込んでいません。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。

日付を渡さなければ、今日までの 30 日。Quaestor が断った時の語は番号と中身が入るので、言い換え表に書けない。

### `spending-advice.consent`

支出の記録を手元の LLM に渡すことに、同意するか取り消す。段は `human`。行う前に確かめる。使うパーツ: `spending-advice`

今の口: `PUT /api/spending-logs/advice/settings`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `consent` | 真偽 | 必須 | `true`、`false` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid JSON body`: 送った中身を読めませんでした。画面を開き直してください。

取り込んである記録の全部の扱いも、合わせて変わる。

### `spending-advice.make`

手元の LLM に助言を作らせる。段は `write`。使うパーツ: `spending-advice`

今の口: `POST /api/spending-logs/advice`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `currency` | 文字、8 文字まで | 任意 | `{$props.currency}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid JSON body`: 送った中身を読めませんでした。画面を開き直してください。
- `消費傾向の LLM 分析は未同意です (spending_advice.consent を有効にしてください)`: 先に、支出の記録を手元の LLM に渡すことに同意してください。
- `対象期間に助言へ渡せる支出ログがありません`: この期間に、助言の元になる支出の記録がありません。先に Quaestor から取り込んでください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。

今日までの 30 日の分。終わるまで待つ。

## 移る先

`#cards`、`#hub-worklog`、`#receipts`、`#spending`
