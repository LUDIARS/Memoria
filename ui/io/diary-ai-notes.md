# AI 記事をさかのぼって作る (`diary-ai-notes`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

日記のある日の作業の記録から、後からでも AI 記事を作れます。1 日に数分かかります。

開く所: `#diary-ai-notes`

受け取る値 (`#diary-ai-notes?名前=値`): `from`、`to`

必須パーツ:

- `diary-note-range`: どの期間をさかのぼるかを決めます。
- `diary-note-days`: まだ記事の無い日を見つけて、作らせます。

## 読む

### `diary-note.days`

日記のある日と、その日から作った AI 記事の数。段は `read`。使うパーツ: `diary-note-days`

今の口: `GET /api/ai/digest/candidates`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `from` | 文字、10 文字まで | 必須 | `{$props.from}` |
| `to` | 文字、10 文字まで | 必須 | `{$props.to}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `days` | 並び | 必ず |
| `days[].articleCount` | 整数 | 必ず |
| `days[].date` | 文字 | 必ず |

1 件も無い時: 「ありません。日記が無いか、もう全部作ってあります。」

断り:

- `from/to (YYYY-MM-DD) required`: 始めの日と終わりの日を、2026-01-31 の形で入れてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

新しい順。

## 行う

### `diary-note.make-range`

期間の中の、まだ AI 記事の無い日を、古い順に全部作る。段は `write`。行う前に確かめる。使うパーツ: `diary-note-days`

**Memoria (C++) に、まだ口が無い。** 今は画面の JavaScript (`native/server/ui/assets/diary.js`) が、1 日ずつ順に頼んでいて、画面を閉じると止まる。 想定する口: `POST /api/ai/digest/run-range`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `from` | 文字、10 文字まで | 必須 | `{$props.from}` |
| `to` | 文字、10 文字まで | 必須 | `{$props.to}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `queued` | 整数 | 必ず |

断り:

- `from/to (YYYY-MM-DD) required`: 始めの日と終わりの日を、2026-01-31 の形で入れてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

裏で動く。様子は、作業の待ち列で見る。

### `diary-note.make`

この日の作業の記録から、AI 記事とネタを作る。段は `write`。使うパーツ: `diary-note-days`

今の口: `POST /api/ai/digest/run-now`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 必須 | `{date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `articles` | 並び | 必ず |
| `seeds` | 並び | 必ず |

断り:

- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

作り終えてから返る (9 分まで)。日付の形は見ていない。AI が失敗した時は 500 で、error に AI の側の文が入る (決まった語ではない)。

## 移る先

`#articles`、`#diary`、`#diary-ai-notes`、`#diary-day`
