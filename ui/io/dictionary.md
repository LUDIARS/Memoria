# 辞書 (`dictionary`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

調べた言葉を、自分の説明で残します。

開く所: `#dictionary`

必須パーツ:

- `dict-list`: 前に調べた言葉の意味を、引き直すためです。
- `dict-add`: 出会った言葉を、忘れる前に残すためです。

## 読む

### `dict.list`

自分用の用語辞書。言葉で絞れる。段は `read`。使うパーツ: `dict-list`

今の口: `GET /api/dictionary`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `q` | 文字、4000 文字まで | 任意 | `{$state.q}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].definition` | 文字 (空あり) | 無い時がある |
| `items[].id` | 整数 | 必ず |
| `items[].link_count` | 整数 | 必ず |
| `items[].notes` | 文字 (空あり) | 無い時がある |
| `items[].term` | 文字 | 必ず |
| `items[].updated_at` | 文字 | 必ず |

1 件も無い時: 「当てはまる単語はありません。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

q は、単語、説明、メモのどれかに含む物で絞る。全部が 1 度に返る。直した日時の新しい順。時刻は UTC の「YYYY-MM-DD HH:MM:SS」で、時間帯の印が無い。画面の口が ISO 8601 (末尾 Z) に直して渡す。

### `dict-hidden-words.list`

今後出さない語。段は `read`。使うパーツ: `dict-hidden-words`

今の口: `GET /api/stopwords`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].word` | 文字 | 必ず |

1 件も無い時: 「ありません。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

## 行う

### `dict.add`

単語を足す。段は `write`。使うパーツ: `dict-add`

今の口: `POST /api/dictionary`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `term` | 文字、4000 文字まで | 必須 | 入力欄「新しい単語」 |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `existed` | 真偽 | 必ず |
| `id` | 整数 | 必ず |

断り:

- `term required`: 単語を書いてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

同じ単語がもうあれば、その番号が返る。

### `dict-hidden-words.remove`

語を、また出すようにする。段は `write`。使うパーツ: `dict-hidden-words`

今の口: `DELETE /api/stopwords/{word}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `word` | 文字 | 必須 | `{word}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `word is not a valid URI component`: この語は読めない形で届きました。画面を開き直してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

口は番地の語をもう一度戻して読む。画面の口は、2 回包んで渡す。

## 移る先

`#dictionary-entry`、`#hub-database`
