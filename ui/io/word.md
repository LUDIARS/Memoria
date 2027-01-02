# 語 (`word`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

ワードクラウドや傾向で見つけた語を、調べる、辞書に足す、出さないようにする所です。

開く所: `#word`

受け取る値 (`#word?名前=値`): `word`、`source`、`cloud`

必須パーツ:

- `dict-word`: 気になった語を、その場で次につなげるためです。

## 行う

### `dict.add`

単語を足す。段は `write`。使うパーツ: `dict-word`

今の口: `POST /api/dictionary`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `term` | 文字 | 必須 | `{$props.word}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `existed` | 真偽 | 必ず |

断り:

- `term required`: 単語を書いてください。

同じ単語がもうあれば、その番号が返る。

### `dict.add-from-cloud`

単語を、出どころのワードクラウドとつないで足す。段は `write`。使うパーツ: `dict-word`

今の口: `POST /api/dictionary/upsert-from-source`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `term` | 文字 | 必須 | `{$props.word}` |
| `source_kind` | `cloud` | 必須 | `cloud` |
| `source_id` | 整数 | 必須 | `{$props.cloud\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `existed` | 真偽 | 必ず |

断り:

- `term required`: 単語を書いてください。
- `source_kind required`: つながりの種類がありません。
- `source_id required`: つながりの相手がありません。

もうある単語の説明とメモは変えず、つなぐだけになる。

### `dict-hidden-words.add`

語を、ワードクラウドと傾向に出さないようにする。段は `write`。行う前に確かめる。使うパーツ: `dict-word`

今の口: `POST /api/stopwords`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `word` | 文字 | 必須 | `{$props.word}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `word required`: 語がありません。

## 移る先

`#dictionary`、`/ui/dig?word={$props.word}&source={$props.source}`
