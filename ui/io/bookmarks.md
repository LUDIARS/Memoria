# ブックマーク (`bookmarks`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

保存したページを探して開きます。

開く所: `#bookmarks`

受け取る値 (`#bookmarks?名前=値`): `category`、`q`、`sort` (初めは created_desc)、`offset`

必須パーツ:

- `bookmark-list`: 前に読んだページを、言葉やカテゴリで見つけるためです。

## 読む

### `bookmarks.list`

保存したページの一覧。段は `read`。使うパーツ: `bookmark-list`

今の口: `GET /api/bookmarks`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `category` | 文字 | 任意 | `{$state.category}` |
| `q` | 文字 | 任意 | `{$state.q}` |
| `sort` | `created_desc` `created_asc` `accessed_desc` `accessed_asc` `title_asc` | 任意 | `{$state.sort}` |
| `limit` | 整数 | 任意 | `100` |
| `offset` | 整数 | 任意 | `{$state.offset\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].access_count` | 整数 | 必ず |
| `items[].categories` | 文字の並び | 必ず |
| `items[].created_at` | 文字 | 必ず |
| `items[].id` | 整数 | 必ず |
| `items[].last_accessed_at` | 文字 (空あり) | 無い時がある |
| `items[].status` | `pending` `done` `error` | 必ず |
| `items[].summary` | 文字 (空あり) | 無い時がある |
| `items[].title` | 文字 | 必ず |
| `items[].url` | 文字 | 必ず |
| `total` | 整数 | 必ず |

1 件も無い時: 「当てはまるブックマークはありません。」

断り:

- `limit must be a number`: 件数の選び方が正しくありません。
- `limit must be a non-negative integer`: 件数の選び方が正しくありません。
- `offset must be a number`: 続きの場所が正しくありません。はじめから開き直してください。
- `offset must be a non-negative integer`: 続きの場所が正しくありません。はじめから開き直してください。

1 度に 200 件まで。題名、URL、要約、メモから探す。created_desc は口の知らない語だが、知らない語は追加日の新しい順になる。時刻は UTC の「YYYY-MM-DD HH:MM:SS」で、時間帯の印が無い。画面の口が ISO 8601 (末尾 Z) に直して渡す。

### `bookmark-categories.list`

カテゴリと、付いているブックマークの数。段は `read`。使うパーツ: `bookmark-list`

今の口: `GET /api/categories`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items` | 並び | 必ず |
| `items[].category` | 文字 | 必ず |
| `items[].count` | 整数 | 必ず |

## 行う

### `bookmarks.add-url`

URL の先を取りに行って保存する。段は `write`。使うパーツ: `bookmark-add`

今の口: `POST /api/bookmarks/from-url`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `url` | 文字 | 必須 | 入力欄「保存するページの URL」 |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `duplicate` | 真偽 | 無い時がある |

断り:

- `url (http/https) required`: http:// か https:// で始まる URL を入れてください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `bookmark authorization required`: Memoria を動かしている PC の画面か、鍵を入れた Chrome 拡張からだけ行えます。
- `application/json required`: 送った中身を読めませんでした。画面を開き直してください。

もう保存してあれば duplicate が付く。取りに行けない時の語は「fetch / save failed: 理由」で、理由が入るので言い換え表に書けない。

## 移る先

`#bookmark`、`#bookmarks`、`#hub-database`、`/ui/database/bookmarks`
