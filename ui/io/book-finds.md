# 新刊と薦める本 (`book-finds`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#book-finds`

必須パーツ:

- `book-release-list`: 好きな著者の新刊を見逃さないようにします。
- `book-suggestion-list`: 次に読む本を見つけます。

## 読む

### `books.releases`

見ている著者とシリーズの新刊。段は `read`。使うパーツ: `book-release-list`

今の口: `GET /api/books/new-releases`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `newReleases[].authors` | 文字の並び | 必ず |
| `newReleases[].coverUrl` | 文字 (空あり) | 無い時がある |
| `newReleases[].id` | 整数 | 必ず |
| `newReleases[].publishedOn` | 文字 (空あり) | 無い時がある |
| `newReleases[].title` | 文字 | 必ず |
| `newReleases[].url` | 文字 (空あり) | 無い時がある |
| `newReleases[].watchValue` | 文字 | 必ず |
| `watchTargets` | 並び | 必ず |
| `watchTargets[].bookCount` | 整数 | 必ず |
| `watchTargets[].kind` | `author` `series` | 必ず |
| `watchTargets[].value` | 文字 | 必ず |

1 件も無い時: 「新刊はまだありません。」

### `books.suggestions`

薦める本。段は `read`。使うパーツ: `book-suggestion-list`

今の口: `GET /api/books/suggestions`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `suggestions[].authors` | 文字の並び | 必ず |
| `suggestions[].coverUrl` | 文字 (空あり) | 無い時がある |
| `suggestions[].id` | 整数 | 必ず |
| `suggestions[].origin` | `llm` `rakuten_ranking` `google_rating` | 必ず |
| `suggestions[].rating` | 数 (空あり) | 無い時がある |
| `suggestions[].reason` | 文字 | 必ず |
| `suggestions[].title` | 文字 | 必ず |
| `suggestions[].url` | 文字 (空あり) | 無い時がある |

1 件も無い時: 「「おすすめを作る」を押すと、本棚の傾向から選びます。」

## 行う

### `books.check-releases`

いま新刊を探す。段は `write`。使うパーツ: `book-release-list`

今の口: `POST /api/books/new-releases/check`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `result.checkedTargets` | 整数 | 必ず |
| `result.errors` | 文字の並び | 必ず |
| `result.found` | 並び | 必ず |

断り:

- `新刊チェックが実行中です`: いま、新刊を探しています。終わるまで待ってください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。

### `books.hide-release`

新刊を見た印を付けて、一覧から下げる。段は `write`。使うパーツ: `book-release-list`

今の口: `POST /api/books/new-releases/{id}/dismiss`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid release id`: 番号が正しくありません。一覧から開き直してください。
- `not found`: 見つかりません。もう消されています。

### `books.make-suggestions`

本棚の傾向から、薦める本を選び直す。段は `write`。使うパーツ: `book-suggestion-list`

今の口: `POST /api/books/suggestions/refresh`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `result.errors` | 文字の並び | 必ず |
| `result.suggestions` | 並び | 必ず |

断り:

- `サジェスト生成が実行中です`: いま、薦める本を選んでいます。終わるまで待ってください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。

### `books.hide-suggestion`

薦められた本を断り、もう出さない。段は `write`。行う前に確かめる。使うパーツ: `book-suggestion-list`

今の口: `POST /api/books/suggestions/{id}/dismiss`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid suggestion id`: 番号が正しくありません。一覧から開き直してください。
- `not found`: 見つかりません。もう消されています。

同じ題名の本は、この後も薦めなくなる。戻す口は無い。

## 移る先

`#books`
