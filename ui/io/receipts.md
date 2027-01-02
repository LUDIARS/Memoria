# レシート (`receipts`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

その日に買った物です。

開く所: `#receipts`

受け取る値 (`#receipts?名前=値`): `date`

必須パーツ:

- `receipt-list`: 何をいくらで買ったかを見るためです。

## 読む

### `log-days.show`

ログで見る日の前後と、選べる日。段は `read`。使うパーツ: `log-day-pick`

**Memoria (C++) に、まだ口が無い。** 今は C++ の画面 (ui/parts.cpp の day_bar) が、前の日、次の日、今日を計算している。宣言では日付を計算できない。 想定する口: `GET /api/worklog/days`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 任意 | `{$props.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `days` | 並び | 必ず |
| `days[].date` | 文字 | 必ず |
| `days[].label` | 文字 | 必ず |
| `label` | 文字 | 必ず |
| `next` | 文字 (空あり) | 無い時がある |
| `previous` | 文字 | 必ず |

断り:

- `invalid date`: 日付を、2026-01-31 の形で入れてください。

label は「2026/1/5 (月)」。days は、見ている日から前へ 30 日と、今日までの 7 日。next は、今日を見ている時は空。

### `spending.list`

Quaestor から取り込んだ支出。段は `read`。使うパーツ: `receipt-list`

今の口: `GET /api/spending-logs`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 任意 | `{$props.date}` |
| `source_kind` | `receipt` `transaction` | 任意 | `receipt` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `daily_summaries[].currency` | 文字 | 必ず |
| `daily_summaries[].total_amount` | 数 | 必ず |
| `records[].amount` | 数 | 必ず |
| `records[].currency` | 文字 | 必ず |
| `records[].id` | 文字 | 必ず |
| `records[].items[].name` | 文字 | 必ず |
| `records[].items[].price` | 数 | 必ず |
| `records[].items[].quantity` | 数 (空あり) | 無い時がある |
| `records[].occurred_at` | ISO 8601 の時刻 (空あり) | 無い時がある |
| `records[].payment.kind` | `credit_card` `bank` `cash` `digital_wallet` `other` `undetermined` | 必ず |
| `records[].payment.label` | 文字 (空あり) | 無い時がある |
| `records[].place.google_maps_url` | 文字 (空あり) | 無い時がある |
| `records[].place.name` | 文字 (空あり) | 無い時がある |
| `records[].purchase_category` | `food` `clothing` `toy` `undetermined` | 必ず |

1 件も無い時: 「この日のレシートはありません。消費傾向の画面で、Quaestor から取り込めます。」、「品の内訳はありません。」

断り:

- `date_from must be on or before date_to`: 始めの日が、終わりの日より後になっています。

date を省いた時は、画面の口が Memoria を動かしている PC の今日を入れる。画面の口は date を、date_from と date_to の両方に入れて渡す。期間や語の形が違う時、口は、見つかった所の並びを JSON の文にして断りの語に入れる。言い換え表に書けない。

### `spending-stays.list`

支出の時刻と、位置の記録を突き合わせた結果。段は `read`。使うパーツ: `receipt-list`

今の口: `GET /api/spending-logs/stays`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 任意 | `{$props.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `days[].entries[].distance_m` | 数 (空あり) | 無い時がある |
| `days[].entries[].enriched_place_name` | 文字 (空あり) | 無い時がある |
| `days[].entries[].record_id` | 文字 | 必ず |
| `days[].entries[].status` | `confirmed_by_gps` `time_matched` `conflict` `no_gps` | 必ず |

1 件も無い時: 「位置の記録とは、突き合わせていません。」

断り:

- `date_from must be on or before date_to`: 始めの日が、終わりの日より後になっています。

date を省いた時は、画面の口が Memoria を動かしている PC の今日を入れる。画面の口は date を、date_from と date_to の両方に入れて渡す。期間や語の形が違う時、口は、見つかった所の並びを JSON の文にして断りの語に入れる。言い換え表に書けない。

## 移る先

`#hub-worklog`、`#receipts`、`#spending`
