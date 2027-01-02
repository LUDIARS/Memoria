# 深く調べる (`digs`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

テーマを決めて、AI に Web を深く調べてもらいます。

開く所: `#digs`

受け取る値 (`#digs?名前=値`): `theme`、`word`、`from`、`parent`、`via`

必須パーツ:

- `dig-ask`: 知りたい事を書いて、調べてもらいます。
- `dig-list`: 前に調べた結果を開き直します。

## 読む

### `dig.engines`

選べる検索エンジン。段は `read`。使うパーツ: `dig-ask`

今の口: `GET /api/dig/engines`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items` | 並び | 必ず |
| `items[].key` | 文字 | 必ず |
| `items[].label` | 文字 | 必ず |

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

### `dig.themes`

ディグのテーマと、調べた数。段は `read`。使うパーツ: `dig-theme-pick`

今の口: `GET /api/dig/themes`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].last_query` | 文字 (空あり) | 必ず |
| `items[].session_count` | 整数 | 必ず |
| `items[].theme` | 文字 | 必ず |

1 件も無い時: 「テーマはまだありません。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

60 件まで。時刻は時差の印の無い UTC (「2026-01-31 03:04:05」)。画面の口で、終わりに Z を付けて返す。付けないと 9 時間ずれて見える。

### `dig.list`

前に調べたディグ。段は `read`。使うパーツ: `dig-list`

今の口: `GET /api/dig`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `theme` | 文字、60 文字まで | 任意 | `{$props.theme}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].created_at` | 文字 | 必ず |
| `items[].id` | 整数 | 必ず |
| `items[].query` | 文字 | 必ず |
| `items[].status` | `pending` `done` `error` | 必ず |
| `items[].theme` | 文字 (空あり) | 必ず |

1 件も無い時: 「まだ何も調べていません。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

新しい順に 30 件まで。時刻は時差の印の無い UTC (「2026-01-31 03:04:05」)。画面の口で、終わりに Z を付けて返す。付けないと 9 時間ずれて見える。

## 行う

### `dig.start`

テーマを決めて、AI に深く調べさせる。段は `write`。使うパーツ: `dig-ask`

今の口: `POST /api/dig`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `query` | 文字、4000 文字まで | 必須 | 入力欄「調べたい事」 |
| `theme` | 文字、60 文字まで | 任意 | 入力欄「テーマ」 |
| `search_engine` | 文字、40 文字まで | 任意 | 入力欄「検索エンジン」 |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `id` | 整数 | 必ず |
| `theme` | 文字 (空あり) | 必ず |

断り:

- `query required`: 調べたい事を書いてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

裏で動く。テーマを空にすると、問いから決める。

### `dig.remove`

ディグを消す。段は `human`。行う前に確かめる。使うパーツ: `dig-list`

今の口: `DELETE /api/dig/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid id`: 番号が正しくありません。一覧から開き直してください。
- `not found`: 見つかりません。もう消されています。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

## 移る先

`#dictionary`、`#dig`、`#digs`、`#hub-ai`
