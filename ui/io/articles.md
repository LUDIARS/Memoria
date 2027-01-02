# AI が書いた記事 (`articles`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

作業の記録から、AI が書いた記事です。

開く所: `#articles`

受け取る値 (`#articles?名前=値`): `from`、`to`

必須パーツ:

- `article-list`: 自分の作業から生まれた記事を探して読みます。

## 読む

### `article.list`

AI が書いた記事の一覧。段は `read`。使うパーツ: `article-list`

今の口: `GET /api/ai/articles`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `limit` | 整数 | 必須 | `200` |
| `from` | 文字、10 文字まで | 任意 | `{$props.from}` |
| `to` | 文字、10 文字まで | 任意 | `{$props.to}` |
| `tag` | 文字の並び | 任意 | `["{$state.tag}","{$state.more}"]` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `articles[].created_at` | ISO 8601 の時刻 | 必ず |
| `articles[].for_date` | 文字 (空あり) | 必ず |
| `articles[].id` | 整数 | 必ず |
| `articles[].note_id` | 文字 (空あり) | 必ず |
| `articles[].origin` | `digest` `requested` | 必ず |
| `articles[].title` | 文字 | 必ず |

1 件も無い時: 「合う記事がありません。毎朝 6 時に、前の日の作業から作ります。記事のネタから頼むか、日記からさかのぼって作る事もできます。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

tag は「分類:値」をいくつでも。全部が付いている記事に絞る。形の違う日付と、「:」の無い tag は、断らずに無視する。limit は 500 まで。全部で何件かは返らない。

### `article.tags`

記事のタグと、付いている数。段は `read`。使うパーツ: `article-list`

今の口: `GET /api/ai/tags`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `tags` | 並び | 必ず |
| `tags[].category` | 文字 | 必ず |
| `tags[].count` | 整数 | 必ず |
| `tags[].value` | 文字 | 必ず |

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

## 移る先

`#article`、`#articles`、`#diary-ai-notes`、`#hub-ai`、`#seeds`
