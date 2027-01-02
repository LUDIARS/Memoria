# 記事のネタ (`seeds`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

作業の記録から、AI が見つけた記事の題材です。

開く所: `#seeds`

必須パーツ:

- `seed-list`: 書いてほしい題材を選び、要らない物を外します。

## 読む

### `seed.list`

まだ記事にしていないネタ。段は `read`。使うパーツ: `seed-list`

今の口: `GET /api/ai/seeds`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `status` | `pending` `requested` `done` `dismissed` | 任意 | `pending` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `seeds[].angle` | 文字 (空あり) | 必ず |
| `seeds[].created_at` | ISO 8601 の時刻 | 必ず |
| `seeds[].for_date` | 文字 (空あり) | 必ず |
| `seeds[].id` | 整数 | 必ず |
| `seeds[].source_refs[].kind` | 文字 | 無い時がある |
| `seeds[].source_refs[].ref` | 文字 | 無い時がある |
| `seeds[].source_refs[].repo` | 文字 (空あり) | 無い時がある |
| `seeds[].summary` | 文字 (空あり) | 必ず |
| `seeds[].title` | 文字 | 必ず |

1 件も無い時: 「ネタはまだありません。毎朝 6 時のまとめで、記事にできそうな物がたまります。」、「元にした物の記録はありません。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

status を省くと pending。新しい順に 100 件まで。

## 行う

### `seed.write`

ネタを 1 本の記事に書くように AI に頼む。段は `write`。使うパーツ: `seed-list`

今の口: `POST /api/ai/seeds/{id}/request`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `article.title` | 文字 | 必ず |

断り:

- `invalid id`: 番号が正しくありません。一覧から開き直してください。
- `not found`: 見つかりません。もう消されています。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

書き終えてから返る (6 分まで)。AI が失敗した時は 500 で、error に AI の側の文が入る (決まった語ではない)。

### `seed.dismiss`

ネタを却下する。段は `human`。行う前に確かめる。使うパーツ: `seed-list`

今の口: `POST /api/ai/seeds/{id}/dismiss`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid id`: 番号が正しくありません。一覧から開き直してください。
- `not found`: 見つかりません。もう消されています。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

元に戻す口は無い。

## 移る先

`#articles`、`#hub-ai`
