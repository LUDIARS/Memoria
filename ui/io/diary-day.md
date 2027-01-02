# 1 日の日記 (`diary-day`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

この日にした事の文と、メモです。

開く所: `#diary-day`

受け取る値 (`#diary-day?名前=値`): `date`

必須パーツ:

- `diary-text`: その日に何をしたかを読み、書き直してもらいます。
- `diary-notes`: AI が知らない事を書き足します。

## 読む

### `diary.weather`

この日に記録した天気。段は `read`。使うパーツ: `diary-weather`

今の口: `GET /api/weather/snapshot/{date}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 必須 | `{$props.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `summary.label` | 文字 | 必ず |
| `summary.precipitation_sum` | 数 (空あり) | 必ず |
| `summary.temp_max` | 数 (空あり) | 必ず |
| `summary.temp_min` | 数 (空あり) | 必ず |

断り:

- `invalid date`: 日付を、2026-01-31 の形で入れてください。
- `no snapshot`: この日の天気は記録していません。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

記録の無い日は 404。予報の元の数も返るが、使わない。

### `diary.day`

1 日の日記と、その日の記録の集計。段は `read`。使うパーツ: `diary-notes`、`diary-text`

今の口: `GET /api/diary/{date}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 必須 | `{$props.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `error` | 文字 (空あり) | 無い時がある |
| `highlights` | 文字 (空あり) | 無い時がある |
| `notes` | 文字 (空あり) | 無い時がある |
| `status` | `absent` `pending` `done` `error` | 必ず |
| `work_content` | 文字 (空あり) | 無い時がある |
| `work_minutes` | 整数 (空あり) | 無い時がある |

断り:

- `invalid date`: 日付を、2026-01-31 の形で入れてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

日記の無い日も 200 で、status が absent になる。live_metrics には、ブックマーク、ディグ、止まっていた時間、アプリ、ゲーム、GPS の集計も入る (画面は別の口で読むか、使わない)。時刻の欄は時差の印の無い UTC (「2026-01-31 03:04:05」)。画面の口で、終わりに Z を付けて返す。付けないと 9 時間ずれて見える。

### `queue.show`

裏で進む作業の、待っている物と終わった物。段は `read`。使うパーツ: `diary-text`

今の口: `GET /api/queue/items`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `diary.items[].date` | 文字 | 無い時がある |
| `diary.items[].enqueuedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `diary.items[].seq` | 整数 | 必ず |

1 件も無い時: 「いまは書いていません。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

列ごとに、いま動いている物が頭に来る。番号 (seq) は列の中でだけ重ならない。終わった物は再起動で消える。外側にも、ブックマークの要約の列と同じ欄が並ぶ。アプリの分類の列は入っていない。

### `diary.sections`

ほかのサービスがこの日に書いた節。段は `read`。使うパーツ: `diary-sections`

今の口: `GET /api/diary/{date}/sections`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 必須 | `{$props.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].markdown` | 文字 | 必ず |
| `items[].source` | 文字 | 必ず |
| `items[].title` | 文字 | 必ず |
| `items[].updated_at` | 文字 | 必ず |

1 件も無い時: 「ほかのサービスが書いた物はありません。」

断り:

- `invalid date`: 日付を、2026-01-31 の形で入れてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

時刻の欄は時差の印の無い UTC (「2026-01-31 03:04:05」)。画面の口で、終わりに Z を付けて返す。付けないと 9 時間ずれて見える。

## 行う

### `diary.make`

この日の日記を AI に書かせる、直させる。段は `write`。行う前に確かめる。使うパーツ: `diary-notes`、`diary-text`

今の口: `POST /api/diary/{date}/generate`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 必須 | `{$props.date}` |
| `improve` | 文字、4000 文字まで | 任意 | 入力欄「直してほしい事」 |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `queue_depth` | 整数 | 必ず |

断り:

- `invalid date`: 日付を、2026-01-31 の形で入れてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

裏で動く。前の文は、書き終えた時に置き換わる。メモは残る。improve の文は、この 1 回だけに効く。

### `diary-note.make`

この日の作業の記録から、AI 記事とネタを作る。段は `write`。使うパーツ: `diary-text`

今の口: `POST /api/ai/digest/run-now`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 必須 | `{$props.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `articles` | 並び | 必ず |
| `seeds` | 並び | 必ず |

断り:

- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

作り終えてから返る (9 分まで)。日付の形は見ていない。AI が失敗した時は 500 で、error に AI の側の文が入る (決まった語ではない)。

### `diary.remove`

この日の日記を消す。段は `human`。行う前に確かめる。使うパーツ: `diary-text`

今の口: `DELETE /api/diary/{date}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 必須 | `{$props.date}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

メモと、ほかのサービスが書いた節も消える。無い日でも、行えたと答える。

### `diary.save-notes`

この日のメモを保存する。段は `write`。使うパーツ: `diary-notes`

今の口: `PATCH /api/diary/{date}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `notes` | 文字 | 必須 | 入力欄「メモと補足」 |
| `date` | 文字、10 文字まで | 必須 | `{$props.date}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid date`: 日付を、2026-01-31 の形で入れてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

日記の無い日では、メモだけの行ができる。長さの上限は無い。

### `diary.section-remove`

ほかのサービスが書いた節を消す。段は `human`。行う前に確かめる。使うパーツ: `diary-sections`

今の口: `DELETE /api/diary/{date}/sections/{source}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 必須 | `{$props.date}` |
| `source` | 文字、64 文字まで | 必須 | `{source}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `local_only`: Memoria を動かしている PC から開いた時だけ使えます。
- `invalid date`: 日付を、2026-01-31 の形で入れてください。
- `invalid source`: この節を書いた元が正しくありません。画面を開き直してください。
- `not found`: 見つかりません。もう消されています。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

## 移る先

`#diary`、`#diary-day-health`、`#diary-day-records`
