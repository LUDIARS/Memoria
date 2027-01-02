# 日記 (`diary`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

1 日の終わりに、その日の記録を AI が文にまとめます。毎日 0 時 5 分に、前の日の分を自動で作ります。

開く所: `#diary`、メニューにある

受け取る値 (`#diary?名前=値`): `month`

必須パーツ:

- `diary-open`: 読みたい日をすぐに開きます。
- `diary-days`: どの日に日記があるかを見て、選びます。
- `diary-weeks`: 1 週間のまとめを選びます。

## 読む

### `diary.month`

ひと月の、日記の行がある日。段は `read`。使うパーツ: `diary-days`

今の口: `GET /api/diary`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `month` | 文字、7 文字まで | 任意 | `{$props.month}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].date` | 文字 | 必ず |
| `items[].notes` | 文字 (空あり) | 必ず |
| `items[].status` | `pending` `done` `error` | 必ず |
| `items[].summary` | 文字 (空あり) | 必ず |
| `items[].work_content` | 文字 (空あり) | 必ず |
| `items[].work_minutes` | 整数 (空あり) | 必ず |
| `month` | 文字 | 必ず |

1 件も無い時: 「この月の日記はまだありません。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

month が無いか、形が違えば今月。メモだけの日も pending になる (書いている途中の日と見分ける欄が無い)。

### `diary-week.list`

ひと月の週報。段は `read`。使うパーツ: `diary-weeks`

今の口: `GET /api/weekly`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `month` | 文字、7 文字まで | 任意 | `{$props.month}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].status` | `pending` `done` `error` | 必ず |
| `items[].summary` | 文字 (空あり) | 必ず |
| `items[].week_end` | 文字 | 必ず |
| `items[].week_start` | 文字 | 必ず |

1 件も無い時: 「この月の週報はまだありません。毎週日曜の夜に自動で作ります。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

まだ作っていない週は返らない。月をまたぐ週は、始まりの月にだけ入る。

### `diary.calendar`

ひと月の全部の日と週の、日記と週報の様子。段は `read`。使うパーツ: `diary-calendar`

**Memoria (C++) に、まだ口が無い。** 今の口は、行のある日だけを返す。日記の無い日、曜日、週の番号、前と次の月、メモだけの日と書いている途中の日の見分けは、サーバの画面が組み立てている (`native/server/src/ui/diary/month_view.cpp`)。 想定する口: `GET /api/diary/calendar?month=`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `month` | 文字、7 文字まで | 任意 | `{$props.month}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `days[].date` | 文字 | 必ず |
| `days[].day` | 整数 | 必ず |
| `days[].isFuture` | 真偽 | 必ず |
| `days[].isToday` | 真偽 | 必ず |
| `days[].state` | `none` `memo` `writing` `done` `error` | 必ず |
| `days[].weekday` | 文字 | 必ず |
| `next` | 文字 | 必ず |
| `previous` | 文字 | 必ず |
| `today` | 文字 | 必ず |
| `weeks[].number` | 整数 | 必ず |
| `weeks[].state` | `none` `writing` `done` `error` | 必ず |
| `weeks[].week_end` | 文字 | 必ず |
| `weeks[].week_start` | 文字 | 必ず |

1 件も無い時: 「日がありません。」、「週がありません。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

month が無ければ今月。weeks は、前の月から続く週も入れる。

## 移る先

`#diary`、`#diary-ai-notes`、`#diary-day`、`#diary-week`、`#settings-profile`
