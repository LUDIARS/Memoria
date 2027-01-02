# 本を登録する (`book-new`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#book-new`

必須パーツ:

- `book-find`: 題名だけで、出版社や表紙まで入れます。
- `book-add-by-hand`: 見つからない本も残します。

## 行う

### `books.lookup`

題名から、本の情報を外のサービスで調べる。段は `write`。使うパーツ: `book-find`

今の口: `POST /api/books/lookup`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `query` | 文字、200 文字まで | 必須 | 入力欄「題名」 |
| `author` | 文字、120 文字まで | 任意 | 入力欄「著者」 |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `candidates` | 並び | 必ず |
| `candidates[].authors` | 文字の並び | 必ず |
| `candidates[].coverUrl` | 文字 (空あり) | 無い時がある |
| `candidates[].isbn13` | 文字 (空あり) | 無い時がある |
| `candidates[].publishedOn` | 文字 (空あり) | 無い時がある |
| `candidates[].publisher` | 文字 (空あり) | 無い時がある |
| `candidates[].series` | 文字 (空あり) | 無い時がある |
| `candidates[].source` | `google_books` `openbd` `ndl` `rakuten` `llm_inferred` | 必ず |
| `candidates[].title` | 文字 | 必ず |
| `match` | 組 (空あり) | 必ず |
| `match.title` | 文字 | 無い時がある |
| `warning` | 文字 (空あり) | 無い時がある |

断り:

- `検索語を1〜200文字で入力してください`: 題名を、1 文字から 200 文字で入れてください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。

何も書き換えない。外のサービスが答えなかった所があれば warning に文が入る。

### `books.add`

調べた本を本棚に入れる。段は `write`。使うパーツ: `book-find`

今の口: `POST /api/books`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `rating` | 整数 (空あり) | 任意 | 入力欄「評価」 |
| `review` | 文字 (空あり) | 任意 | 入力欄「感想」 |
| `title` | 文字、300 文字まで | 必須 | `{title}` |
| `authors` | 文字の並び | 任意 | `{authors}` |
| `isbn13` | 文字 (空あり) | 任意 | `{isbn13}` |
| `publisher` | 文字 (空あり) | 任意 | `{publisher}` |
| `series` | 文字 (空あり) | 任意 | `{series}` |
| `publishedOn` | 文字 (空あり) | 任意 | `{publishedOn}` |
| `coverUrl` | 文字 (空あり) | 任意 | `{coverUrl}` |
| `source` | 文字 | 任意 | `{source}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid book`: 本の中身に正しくない所があります。題名は 300 文字まで、評価は 1 から 5 です。
- `同じ ISBN の本がもうあります`: 同じ本が、もう本棚にあります。

source は google_books openbd ndl rakuten manual import llm_inferred のどれか。

### `books.add-by-hand`

題名と著者だけで、本を本棚に入れる。段は `write`。使うパーツ: `book-add-by-hand`

今の口: `POST /api/books`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `title` | 文字、300 文字まで | 必須 | 入力欄「題名」 |
| `author` | 文字、120 文字まで | 任意 | 入力欄「著者」 |
| `rating` | 整数 (空あり) | 任意 | 入力欄「評価」 |
| `review` | 文字 (空あり) | 任意 | 入力欄「感想」 |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid book`: 本の中身に正しくない所があります。題名は 300 文字まで、評価は 1 から 5 です。
- `同じ ISBN の本がもうあります`: 同じ本が、もう本棚にあります。

画面の口は、平らな入力を受けて、今の口の形に組み直す。今の口は authors の並びを受けるので、author を 1 人だけの並びにして渡す。

## 移る先

`#books`
