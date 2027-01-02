# 本棚 (`books`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

良かった本を残すと、その著者の新刊と、次の 1 冊が見つかります。

開く所: `#books`

必須パーツ:

- `book-shelf`: 読んで良かった本を、評価と感想と一緒に見返します。

## 読む

### `books.list`

本棚の本。評価の高い順。段は `read`。使うパーツ: `book-shelf`、`book-shelf-list`

今の口: `GET /api/books`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `limit` | 整数 | 任意 | `1`、`{$state.limit\|num}` |
| `q` | 文字、200 文字まで | 任意 | `{$state.q}` |
| `minRating` | 整数 | 任意 | `{$state.least\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `books[].authors` | 文字の並び | 必ず |
| `books[].coverUrl` | 文字 (空あり) | 無い時がある |
| `books[].id` | 整数 | 必ず |
| `books[].publishedOn` | 文字 (空あり) | 無い時がある |
| `books[].publisher` | 文字 (空あり) | 無い時がある |
| `books[].rating` | 整数 (空あり) | 無い時がある |
| `books[].readOn` | 文字 (空あり) | 無い時がある |
| `books[].review` | 文字 (空あり) | 無い時がある |
| `books[].tags` | 文字の並び | 必ず |
| `books[].title` | 文字 | 必ず |
| `counts.rated` | 整数 | 必ず |
| `counts.total` | 整数 | 必ず |

1 件も無い時: 「当てはまる本はありません。まだ 1 冊も無ければ、「本を登録する」から入れてください。」

断り:

- `invalid books query`: 探し方が正しくありません。探す言葉は 200 文字までです。

limit は 1 から 1000。counts は絞り込みに関わらない。favorites は、設定に関わらず ★4 から上を数える。

### `books.config`

新刊と、薦める本の設定。段は `read`。使うパーツ: `book-shelf`

今の口: `GET /api/books/config`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `watchMinRating` | 整数 | 必ず |

楽天のアプリ ID は、終わりの 4 文字のほかを隠した形で返る。

## 行う

### `books.rate`

本の評価を変える。段は `write`。使うパーツ: `book-shelf-list`

今の口: `PATCH /api/books/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `rating` | 整数 (空あり) | 必須 | 入力欄「評価」 |
| `id` | 整数 | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid book id`: 番号が正しくありません。一覧から開き直してください。
- `invalid patch`: 評価は、1 から 5 の整数で入れてください。
- `book not found`: この本は、もう本棚にありません。

評価は 1 から 5。空なら評価なし。

### `books.remove`

本を本棚から消す。段は `human`。行う前に確かめる。使うパーツ: `book-shelf-list`

今の口: `DELETE /api/books/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid book id`: 番号が正しくありません。一覧から開き直してください。
- `book not found`: この本は、もう本棚にありません。

## 移る先

`#book-finds`、`#book-new`、`#book-settings`
