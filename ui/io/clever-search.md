# 記録の全体から探す (`clever-search`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開発、会話、知識、日記、タスクを、1 つの言葉でまとめて探します。

開く所: `#clever-search`

必須パーツ:

- `search-make`: どこに書いたか覚えていない事を、見つけるためです。
- `search-list`: 前に探した結果を、もう一度読むためです。

## 読む

### `search-reports.list`

残してある報告。段は `read`。使うパーツ: `search-list`

今の口: `GET /api/clever-search/reports`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `limit` | 整数 | 任意 | `30` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].createdAt` | ISO 8601 の時刻 | 必ず |
| `items[].id` | 整数 | 必ず |
| `items[].query` | 文字 | 必ず |
| `items[].totalHits` | 整数 | 必ず |

1 件も無い時: 「まだ報告はありません。」

断り:

- `limit must be an integer from 1 to 100`: 件数は、1 から 100 までです。
- `local_only`: Memoria を動かしている PC から開いた時だけ使えます。

Memoria を動かしている PC からだけ使える。

## 行う

### `search.make`

Memoria の記録全体とタスクから探し、報告として残す。段は `write`。使うパーツ: `search-make`

今の口: `POST /api/clever-search`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `query` | 文字、120 文字まで | 必須 | 入力欄「探したい言葉」 |
| `refresh` | 真偽 | 任意 | 入力欄「残してある報告を使わずに、作り直す」 |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `cached` | 真偽 | 必ず |
| `reportId` | 整数 | 必ず |

断り:

- `query must be a string`: 探したい言葉を書いてください。
- `query is required`: 探したい言葉を書いてください。
- `query must be 120 characters or fewer`: 探す言葉は、120 文字までにしてください。
- `refresh must be a boolean`: 送った中身を読めませんでした。画面を開き直してください。
- `local_only`: Memoria を動かしている PC から開いた時だけ使えます。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。

Memoria を動かしている PC からだけ使える。同じ語の報告がもうあれば、それを返す。答えには報告の全部も入るが、画面の口は番号だけを渡す。

## 移る先

`#hub-database`、`#search-report`
