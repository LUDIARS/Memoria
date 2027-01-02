# 調べた結果 (`dig`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

1 つの問いについて、集まった記事と AI のまとめです。

開く所: `#dig`

受け取る値 (`#dig?名前=値`): `id`、`parent`、`via`

必須パーツ:

- `dig-result`: 問いの答えを、まとめで読みます。
- `dig-sources`: 元の記事を確かめ、残したい物をブックマークに入れます。

## 読む

### `dig.show`

ディグ 1 つの様子と結果。段は `read`。使うパーツ: `dig-cloud-make`、`dig-dictionary`、`dig-result`、`dig-sources`、`dig-word-graph`

今の口: `GET /api/dig/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `created_at` | 文字 | 必ず |
| `error` | 文字 (空あり) | 必ず |
| `id` | 整数 | 必ず |
| `preview` | 組 (空あり) | 必ず |
| `preview.ai_overview` | 文字 | 無い時がある |
| `preview.results[].domain` | 文字 | 無い時がある |
| `preview.results[].snippet` | 文字 | 無い時がある |
| `preview.results[].title` | 文字 | 無い時がある |
| `preview.results[].url` | 文字 | 無い時がある |
| `query` | 文字 | 必ず |
| `raw_results` | 組 (空あり) | 必ず |
| `raw_results.results[].domain` | 文字 | 無い時がある |
| `raw_results.results[].snippet` | 文字 | 無い時がある |
| `raw_results.results[].title` | 文字 | 無い時がある |
| `raw_results.results[].url` | 文字 | 無い時がある |
| `result` | 組 (空あり) | 必ず |
| `result.sources` | 並び | 無い時がある |
| `result.sources[].snippet` | 文字 | 無い時がある |
| `result.sources[].title` | 文字 | 無い時がある |
| `result.sources[].topics` | 文字の並び | 無い時がある |
| `result.sources[].url` | 文字 | 無い時がある |
| `result.summary` | 文字 | 無い時がある |
| `status` | `pending` `done` `error` | 必ず |
| `theme` | 文字 (空あり) | 必ず |

1 件も無い時: 「見つかったページはありません。」、「集まった記事はありません。」

断り:

- `not found`: 見つかりません。もう消されています。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

調べている間に、raw_results、preview、result の順に入る。同じ中身の JSON の文字の欄 (result_json など) と、レビューから来た印も返るが、使わない。

### `dig.list`

前に調べたディグ。段は `read`。使うパーツ: `dig-word-graph`

今の口: `GET /api/dig`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items` | 並び | 必ず |

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

新しい順に 30 件まで。時刻は時差の印の無い UTC (「2026-01-31 03:04:05」)。画面の口で、終わりに Z を付けて返す。付けないと 9 時間ずれて見える。

### `dict-hidden-words.list`

今後出さない語。段は `read`。使うパーツ: `dig-word-graph`

今の口: `GET /api/stopwords`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items` | 並び | 必ず |

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

### `dict.list`

自分用の用語辞書。言葉で絞れる。段は `read`。使うパーツ: `dig-dictionary-now`

今の口: `GET /api/dictionary`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `q` | 文字、4000 文字まで | 任意 | `{$props.term}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].definition` | 文字 (空あり) | 無い時がある |
| `items[].id` | 整数 | 必ず |
| `items[].term` | 文字 | 必ず |

1 件も無い時: 「この言葉は、まだ辞書にありません。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

q は、単語、説明、メモのどれかに含む物で絞る。全部が 1 度に返る。直した日時の新しい順。時刻は UTC の「YYYY-MM-DD HH:MM:SS」で、時間帯の印が無い。画面の口が ISO 8601 (末尾 Z) に直して渡す。

## 行う

### `dig.remove`

ディグを消す。段は `human`。行う前に確かめる。使うパーツ: `dig-result`

今の口: `DELETE /api/dig/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid id`: 番号が正しくありません。一覧から開き直してください。
- `not found`: 見つかりません。もう消されています。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

### `dig-cloud.make`

ディグで集まった記事から、ワードクラウドを作る。段は `write`。使うパーツ: `dig-cloud-make`

今の口: `POST /api/wordcloud`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `origin` | `bookmarks` `dig` | 必須 | `dig` |
| `digId` | 整数 | 必須 | `{$props.id\|num}` |
| `parentCloudId` | 整数 | 任意 | `{$props.parent\|num}` |
| `parentWord` | 文字、400 文字まで | 任意 | `{$props.via}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `id` | 整数 | 必ず |

断り:

- `body required`: 送った中身を読めませんでした。画面を開き直してください。
- `origin must be bookmarks or dig`: 送った中身を読めませんでした。画面を開き直してください。
- `dig session not found`: 元のディグが見つかりません。もう消されています。
- `dig has no sources`: このディグには、集まった記事がありません。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

裏で動く。調べ終えていないディグでは「dig status: pending」のように、様子の入った文で断る (決まった語ではない)。

### `dict.add-from-source`

単語を足して、出どころの記録とつなぐ。段は `write`。行う前に確かめる。使うパーツ: `dig-dictionary`

今の口: `POST /api/dictionary/upsert-from-source`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `term` | 文字、4000 文字まで | 必須 | `{$reads.dig.query}` |
| `source_kind` | `dig` `cloud` `bookmark` | 必須 | `dig` |
| `source_id` | 整数 | 必須 | `{$reads.dig.id}` |
| `definition` | 文字 | 任意 | `{$reads.dig.result.summary}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `existed` | 真偽 | 必ず |

断り:

- `term required`: 単語を書いてください。
- `source_kind required`: つなぐ記録を選び直してください。
- `source_id required`: つなぐ記録を選び直してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

もうある単語では、渡した説明とメモだけが書き換わる。渡さなければ、つなぐだけになる。

### `dig.keep-pages`

ディグで集まったページをブックマークに入れる。段は `write`。使うパーツ: `dig-sources`

今の口: `POST /api/dig/{id}/save`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `urls` | 文字の並び | 必須 | 入力欄「ブックマークに入れる記事」 |
| `id` | 整数 | 必須 | `{$props.id\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `results[].error` | 文字 | 無い時がある |
| `results[].status` | `queued` `duplicate` `skipped` `error` | 必ず |
| `results[].url` | 文字 | 必ず |

断り:

- `urls[] required`: ページを選んでください。
- `urls must be 50 or fewer`: 一度に保存できるのは、50 件までです。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

ディグの番号は見ていない (無い番号でも、渡した URL を保存する)。

## 移る先

`#dig-cloud`、`#digs`
