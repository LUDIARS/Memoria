# ブックマーク 1 つ (`bookmark`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

保存したページの要約を読み、メモを書きます。

開く所: `#bookmark`

受け取る値 (`#bookmark?名前=値`): `id`、`cloud`

必須パーツ:

- `bookmark-view`: 何のページだったかを、開かずに思い出すためです。
- `bookmark-edit`: 後で探せるように、カテゴリとメモを付けるためです。

## 読む

### `bookmarks.show`

保存したページ 1 つと、いちばん新しいワードクラウド。段は `read`。使うパーツ: `bookmark-edit`、`bookmark-more`、`bookmark-view`、`bookmark-words`

今の口: `GET /api/bookmarks/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `access_count` | 整数 | 必ず |
| `categories` | 文字の並び | 必ず |
| `created_at` | 文字 | 必ず |
| `error` | 文字 (空あり) | 無い時がある |
| `html_path` | 文字 | 必ず |
| `id` | 整数 | 必ず |
| `last_accessed_at` | 文字 (空あり) | 無い時がある |
| `memo` | 文字 | 必ず |
| `status` | `pending` `done` `error` | 必ず |
| `summary` | 文字 (空あり) | 無い時がある |
| `title` | 文字 | 必ず |
| `url` | 文字 | 必ず |
| `wordcloud` | 組 (空あり) | 無い時がある |
| `wordcloud.result.words[].kept` | 真偽 | 無い時がある |
| `wordcloud.result.words[].sources` | 数 | 無い時がある |
| `wordcloud.result.words[].weight` | 数 | 無い時がある |
| `wordcloud.result.words[].word` | 文字 | 無い時がある |

1 件も無い時: 「語はありません。」

断り:

- `not found`: 見つかりません。もう消されています。

wordcloud は、でき上がった物だけ。作っている途中の物は word-clouds.show で読む。words からは、画面の口が「今後出さない語」(user_stopwords) を除いて渡す。今は C++ の画面 (ui/words/word_list.cpp) が除いている。時刻は UTC の「YYYY-MM-DD HH:MM:SS」で、時間帯の印が無い。画面の口が ISO 8601 (末尾 Z) に直して渡す。

### `word-clouds.show`

ワードクラウド 1 つ。作っている途中の物も返す。段は `read`。使うパーツ: `bookmark-cloud`

今の口: `GET /api/wordcloud/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.cloud\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `error` | 文字 (空あり) | 必ず |
| `label` | 文字 | 必ず |
| `result.words[].kept` | 真偽 | 無い時がある |
| `result.words[].sources` | 数 | 無い時がある |
| `result.words[].weight` | 数 | 無い時がある |
| `result.words[].word` | 文字 | 無い時がある |
| `status` | `pending` `done` `error` | 必ず |

1 件も無い時: 「語はありません。」

断り:

- `not found`: 見つかりません。もう消されています。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

words からは、画面の口が「今後出さない語」(user_stopwords) を除いて渡す。今は C++ の画面 (ui/words/word_list.cpp) が除いている。まとめた物の parent_word には、元のワードクラウドの番号の並びが入る。時刻は UTC の「YYYY-MM-DD HH:MM:SS」で、時間帯の印が無い。画面の口が ISO 8601 (末尾 Z) に直して渡す。

### `bookmark-accesses.list`

開いた日時。段は `read`。使うパーツ: `bookmark-accesses`

今の口: `GET /api/bookmarks/{id}/accesses`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].accessed_at` | 文字 | 必ず |
| `items[].id` | 整数 | 必ず |

1 件も無い時: 「まだ開いていません。」

新しい 50 件まで。時刻は UTC の「YYYY-MM-DD HH:MM:SS」で、時間帯の印が無い。画面の口が ISO 8601 (末尾 Z) に直して渡す。

## 行う

### `bookmarks.summarize`

要約を AI に作り直させる。段は `write`。使うパーツ: `bookmark-view`

今の口: `POST /api/bookmarks/{id}/resummarize`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$reads.page.id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `not found`: 見つかりません。もう消されています。
- `html file missing`: 保存したページが残っていないので、要約を作れません。
- `bookmark authorization required`: Memoria を動かしている PC の画面か、鍵を入れた Chrome 拡張からだけ行えます。

裏で動く。終わるまで status は pending。

### `bookmarks.edit`

メモとカテゴリを直す。段は `write`。使うパーツ: `bookmark-edit`

今の口: `PATCH /api/bookmarks/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `categories` | 文字 | 任意 | 入力欄「カテゴリ」 |
| `memo` | 文字 | 任意 | 入力欄「メモ」 |
| `id` | 整数 | 必須 | `{$reads.page.id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `not found`: 見つかりません。もう消されています。

今の口は categories を文字の並びで受ける。画面の口が、カンマで区切った 1 つの文を並びに分けて渡す。

### `bookmark-clouds.make`

このページから、語を AI に抜き出させる。段は `write`。使うパーツ: `bookmark-cloud-make`

今の口: `POST /api/bookmarks/{id}/wordcloud`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `id` | 整数 | 必ず |

断り:

- `not found`: 見つかりません。もう消されています。

### `bookmarks.copy-to-note`

保存したページを、Tabula の記事にする。段は `human`。行う前に確かめる。使うパーツ: `bookmark-more`

今の口: `POST /api/bookmarks/{id}/reparse`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$reads.page.id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid id`: 番号が正しくありません。一覧から開き直してください。
- `bookmark snapshot not found`: 保存したページが残っていないので、記事にできません。
- `cannot read the saved snapshot`: 保存したページを読めませんでした。
- `snapshot contained no document`: 保存したページに、記事にできる文がありませんでした。
- `Invalid Tabula response`: Tabula の答えを読めませんでした。少し待ってから、もう一度試してください。
- `Tabula import token is required`: Tabula へ送る鍵が設定されていません。Memoria を動かしている PC の設定を見てください。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `local_tabula_only`: Memoria を動かしている PC から開いた時だけ使えます。
- `Invalid URL`: Tabula の番地が正しくありません。Memoria を動かしている PC の設定を見てください。
- `Invalid Tabula endpoint`: Tabula の番地が正しくありません。Memoria を動かしている PC の設定を見てください。
- `Invalid MEMORIA_TABULA_MODE`: Tabula を手元と共有のどちらで使うかの設定が、正しくありません。Memoria を動かしている PC の設定を見てください。
- `MEMORIA_TABULA_URL is required from the service catalog`: 手元の Tabula の番地が設定されていません。Memoria を動かしている PC の設定を見てください。
- `TABULA_URL is required`: 共有の Tabula の番地が設定されていません。Memoria を動かしている PC の設定を見てください。

同じ中身なら、同じ鍵で送る。Tabula が断った時の語は番号が入るので、言い換え表に書けない。

### `bookmarks.remove`

ブックマークと、保存したページを消す。段は `human`。行う前に確かめる。使うパーツ: `bookmark-more`

今の口: `DELETE /api/bookmarks/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$reads.page.id}` |

答えの中身は使わない。行えたかどうかだけを見る。

## 移る先

`#bookmark`、`#bookmarks`、`#word`、`/api/bookmarks/{$props.id}/html`
