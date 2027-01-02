# 1 週間の週報 (`diary-week`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

1 週間の日記を、AI が 1 つにまとめた文です。

開く所: `#diary-week`

受け取る値 (`#diary-week?名前=値`): `week`

必須パーツ:

- `diary-week-text`: その週に何が進んだかを、まとめて読みます。

## 読む

### `diary-week.show`

1 週間の週報。段は `read`。使うパーツ: `diary-week-text`

今の口: `GET /api/weekly/{weekStart}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `week` | 文字、10 文字まで | 必須 | `{$props.week}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `error` | 文字 (空あり) | 無い時がある |
| `github_summary.repos[].count` | 整数 | 無い時がある |
| `github_summary.repos[].repo` | 文字 | 無い時がある |
| `github_summary.repos[].samples[].message` | 文字 | 無い時がある |
| `github_summary.repos[].samples[].sha` | 文字 | 無い時がある |
| `status` | `absent` `pending` `done` `error` | 必ず |
| `summary` | 文字 (空あり) | 無い時がある |
| `week_end` | 文字 | 必ず |
| `week_start` | 文字 | 必ず |

1 件も無い時: 「コミットの記録はありません。週報を書いた時に数えます。」、「ありません。」

断り:

- `invalid week_start`: 週の始まりの日を、2026-01-31 の形で入れてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

作っていない週も 200 で、status が absent になる。月曜でない日を渡すと、その週の月曜に直して答える。ただし週報がある週では、月曜を渡さないと見つからない。

### `queue.show`

裏で進む作業の、待っている物と終わった物。段は `read`。使うパーツ: `diary-week-text`

今の口: `GET /api/queue/items`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `weekly.items[].enqueuedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `weekly.items[].seq` | 整数 | 必ず |
| `weekly.items[].weekStart` | 文字 | 無い時がある |

1 件も無い時: 「いまは書いていません。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

列ごとに、いま動いている物が頭に来る。番号 (seq) は列の中でだけ重ならない。終わった物は再起動で消える。外側にも、ブックマークの要約の列と同じ欄が並ぶ。アプリの分類の列は入っていない。

## 行う

### `diary-week.make`

この週の週報を AI に書かせる。段は `write`。行う前に確かめる。使うパーツ: `diary-week-text`

今の口: `POST /api/weekly/{weekStart}/generate`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `week` | 文字、10 文字まで | 必須 | `{$props.week}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid week_start`: 週の始まりの日を、2026-01-31 の形で入れてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

裏で動く。前の文は、書き終えた時に置き換わる。

### `diary-week.remove`

この週の週報を消す。段は `human`。行う前に確かめる。使うパーツ: `diary-week-text`

今の口: `DELETE /api/weekly/{weekStart}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `week` | 文字、10 文字まで | 必須 | `{$props.week}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

無い週でも、行えたと答える。

## 移る先

`#diary`
