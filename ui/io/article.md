# AI が書いた記事を読む (`article`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

記事の本文と、元にした物です。

開く所: `#article`

受け取る値 (`#article?名前=値`): `id`

必須パーツ:

- `article-view`: 記事を読み、残したい物はノートに写します。

## 読む

### `article.show`

AI が書いた記事 1 つ。段は `read`。使うパーツ: `article-view`

今の口: `GET /api/ai/articles/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `article.body_md` | 文字 | 必ず |
| `article.created_at` | ISO 8601 の時刻 | 必ず |
| `article.for_date` | 文字 (空あり) | 必ず |
| `article.note_id` | 文字 (空あり) | 必ず |
| `article.origin` | `digest` `requested` | 必ず |
| `article.source_refs[].kind` | 文字 | 無い時がある |
| `article.source_refs[].ref` | 文字 | 無い時がある |
| `article.source_refs[].repo` | 文字 (空あり) | 無い時がある |
| `article.tags[].category` | 文字 | 必ず |
| `article.tags[].value` | 文字 | 必ず |
| `article.title` | 文字 | 必ず |

1 件も無い時: 「タグは付いていません。」、「元にした物の記録はありません。」

断り:

- `invalid id`: 番号が正しくありません。一覧から開き直してください。
- `not found`: 見つかりません。もう消されています。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

## 行う

### `article.to-tabula`

記事を Tabula のノートに写す。段は `write`。使うパーツ: `article-view`

今の口: `POST /api/ai/articles/{id}/transcribe`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `url` | 文字 | 必ず |

断り:

- `invalid id`: 番号が正しくありません。一覧から開き直してください。
- `not found`: 見つかりません。もう消されています。
- `local_tabula_only`: Memoria を動かしている PC から開いた時だけ使えます。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

2 回目からは、同じノートを開く。Tabula が答えない時は 502 で、error に Tabula の側の文が入る (決まった語ではない)。

## 移る先

`#articles`、`/api/ai/articles/{$props.id}/export.md`
