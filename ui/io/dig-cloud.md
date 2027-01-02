# ワードクラウド (`dig-cloud`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

集まった記事から AI が抜き出した語です。語から、さらに掘れます。

開く所: `#dig-cloud`

受け取る値 (`#dig-cloud?名前=値`): `id`

必須パーツ:

- `dig-cloud-view`: このワードクラウドが何の話かを知ります。
- `dig-cloud-words`: 気になる語を見つけて、次に掘る所を決めます。

## 読む

### `word-clouds.show`

ワードクラウド 1 つ。作っている途中の物も返す。段は `read`。使うパーツ: `dig-cloud-own-word`、`dig-cloud-pages`、`dig-cloud-view`、`dig-cloud-words`

今の口: `GET /api/wordcloud/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `error` | 文字 (空あり) | 必ず |
| `id` | 整数 | 必ず |
| `label` | 文字 | 必ず |
| `origin` | `bookmarks` `bookmark` `dig` `merged` | 必ず |
| `parent_cloud_id` | 整数 (空あり) | 必ず |
| `parent_word` | 文字 (空あり) | 必ず |
| `related_pages[].kind` | `bookmark` `dig-source` | 必ず |
| `related_pages[].snippet` | 文字 | 必ず |
| `related_pages[].title` | 文字 | 必ず |
| `related_pages[].url` | 文字 | 必ず |
| `result` | 組 (空あり) | 必ず |
| `result.merged_from[].id` | 整数 | 無い時がある |
| `result.merged_from[].label` | 文字 | 無い時がある |
| `result.summary` | 文字 | 無い時がある |
| `result.words[].kept` | 真偽 | 無い時がある |
| `result.words[].reason` | 文字 | 無い時がある |
| `result.words[].sources` | 数 | 無い時がある |
| `result.words[].weight` | 数 | 無い時がある |
| `result.words[].word` | 文字 | 無い時がある |
| `status` | `pending` `done` `error` | 必ず |

1 件も無い時: 「元のワードクラウドの記録はありません。」、「語はありません。」、「ページはありません。」

断り:

- `not found`: 見つかりません。もう消されています。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

words からは、画面の口が「今後出さない語」(user_stopwords) を除いて渡す。今は C++ の画面 (ui/words/word_list.cpp) が除いている。まとめた物の parent_word には、元のワードクラウドの番号の並びが入る。時刻は UTC の「YYYY-MM-DD HH:MM:SS」で、時間帯の印が無い。画面の口が ISO 8601 (末尾 Z) に直して渡す。

### `dig-cloud.around`

ワードクラウドの親と子のつながり。段は `read`。使うパーツ: `dig-cloud-around`

今の口: `GET /api/wordcloud/{id}/graph`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |
| `radius` | 整数 | 任意 | `3` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `nodes` | 並び | 必ず |
| `nodes[].depth` | 整数 | 必ず |
| `nodes[].id` | 整数 | 必ず |
| `nodes[].label` | 文字 | 必ず |
| `nodes[].origin` | `bookmarks` `bookmark` `dig` `merged` | 必ず |
| `nodes[].parent_word` | 文字 (空あり) | 必ず |
| `nodes[].summary` | 文字 | 必ず |
| `nodes[].top_words` | 並び | 必ず |
| `nodes[].top_words[].word` | 文字 | 必ず |
| `nodes[].truncated_children` | 整数 | 必ず |

1 件も無い時: 「つながるワードクラウドはありません。」

断り:

- `not found`: 見つかりません。もう消されています。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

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

単語を足す。段は `write`。使うパーツ: `dig-cloud-words`

今の口: `POST /api/dictionary`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `term` | 文字、4000 文字まで | 必須 | `{word}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `existed` | 真偽 | 必ず |

断り:

- `term required`: 単語を書いてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

同じ単語がもうあれば、その番号が返る。

### `dict.add-from-source`

単語を足して、出どころの記録とつなぐ。段は `write`。使うパーツ: `dig-cloud-words`

今の口: `POST /api/dictionary/upsert-from-source`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `term` | 文字、4000 文字まで | 必須 | `{word}` |
| `source_kind` | `dig` `cloud` `bookmark` | 必須 | `cloud` |
| `source_id` | 整数 | 必須 | `{$reads.cloud.id}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `existed` | 真偽 | 必ず |

断り:

- `term required`: 単語を書いてください。
- `source_kind required`: つなぐ記録を選び直してください。
- `source_id required`: つなぐ記録を選び直してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

もうある単語では、渡した説明とメモだけが書き換わる。渡さなければ、つなぐだけになる。

### `dict-hidden-words.add`

語を、ワードクラウドと傾向に出さないようにする。段は `write`。行う前に確かめる。使うパーツ: `dig-cloud-words`

今の口: `POST /api/stopwords`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `word` | 文字 | 必須 | `{word}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `word required`: 語を書いてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

### `dig-word.check`

語が、いまのワードクラウドと関係があるかを AI に見てもらう。段は `write`。使うパーツ: `dig-cloud-own-word`

今の口: `POST /api/wordcloud/validate-word`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `word` | 文字、400 文字まで | 必須 | `{$state.word}` |
| `context` | 文字 | 必須 | `{$reads.cloud.result.summary??$reads.cloud.label}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `reason` | 文字 | 必ず |
| `related` | 真偽 | 必ず |

断り:

- `word and context required`: 語を書いてください。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

何も残らない。AI の返事を読めない時は、関係が無いと答える。AI が失敗した時は 500 で、error に AI の側の文が入る。

### `dig-cloud.merge`

いくつかのワードクラウドを 1 つにまとめる。段は `write`。使うパーツ: `dig-cloud-around`

今の口: `POST /api/wordcloud/merge`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `cloudIds` | 文字の並び | 必須 | 入力欄「まとめるワードクラウド」 |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `id` | 整数 | 必ず |

断り:

- `cloudIds[] (>=2) required`: まとめるワードクラウドを 2 つ以上選んでください。
- `need at least 2 completed clouds`: でき上がっているワードクラウドを 2 つ以上選んでください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

元のワードクラウドは残る。番号は文字でも受ける。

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

`#dig-cloud`、`#digs`
