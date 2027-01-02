# おすすめの順の記事 (`news-discover`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

興味のテーマに合う記事から並べます。

開く所: `#news-discover`

必須パーツ:

- `news-article-list`: 自分の興味に合う記事を、上から選んで読みます。

## 読む

### `news.articles`

記事の一覧。段は `read`。使うパーツ: `news-article-list`

今の口: `GET /api/rss/articles`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `sort` | `score` `published` | 必須 | `{$props.sort}` |
| `starred` | 文字、1 文字まで | 任意 | `{$props.starred}` |
| `limit` | 整数 | 必須 | `60` |
| `offset` | 整数 | 任意 | `{$state.offset\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].ai_matched` | 文字 (空あり) | 必ず |
| `items[].ai_reason` | 文字 (空あり) | 必ず |
| `items[].ai_score` | 数 (空あり) | 必ず |
| `items[].ai_status` | `pending` `done` `skip` `error` | 必ず |
| `items[].ai_summary` | 文字 (空あり) | 必ず |
| `items[].feed_kind` | `rss` `hatena` `google_trends` | 必ず |
| `items[].feed_title` | 文字 (空あり) | 必ず |
| `items[].id` | 整数 | 必ず |
| `items[].published_at` | ISO 8601 の時刻 (空あり) | 必ず |
| `items[].read_at` | ISO 8601 の時刻 (空あり) | 必ず |
| `items[].starred` | 整数 | 必ず |
| `items[].summary` | 文字 (空あり) | 必ず |
| `items[].title` | 文字 | 必ず |
| `items[].url` | 文字 | 必ず |

1 件も無い時: 「[{"when":{"path":"$state.offset","is":"0"},"value":"{$props.nothing}"},"ここから先に、記事はありません。"]」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

starred は 1 の時だけ、印を付けた物に絞る。limit は 200 まで。全部で何件かは返らない。feed_id、category、kind、min_score、unread でも絞れる。meta_json は Google トレンドの検索の数と関連の記事が入った JSON の文字。

### `news.rising-words`

Google トレンドの記事の、検索の数と関連の記事。段は `read`。使うパーツ: `news-rising-words`

**Memoria (C++) に、まだ口が無い。** 今は記事の meta_json に JSON の文字で入っていて、サーバの画面が読み解いている (`native/server/src/ui/rss/article_card.cpp`)。宣言の画面は、文字の中を読めない。 想定する口: `GET /api/rss/articles/trends`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `limit` | 整数 | 任意 | `20` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].feed_title` | 文字 (空あり) | 必ず |
| `items[].id` | 整数 | 必ず |
| `items[].published_at` | ISO 8601 の時刻 (空あり) | 必ず |
| `items[].related[].source` | 文字 | 必ず |
| `items[].related[].title` | 文字 | 必ず |
| `items[].related[].url` | 文字 (空あり) | 必ず |
| `items[].title` | 文字 | 必ず |
| `items[].traffic` | 文字 (空あり) | 必ず |

1 件も無い時: 「トレンドのフィードに、新しい言葉はありません。」、「関連の記事はありません。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

新しい順。related は 3 件まで。

## 行う

### `news.refresh-all`

全部のフィードを今すぐ取りに行く。段は `write`。使うパーツ: `news-refresh`

今の口: `POST /api/rss/refresh`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `feeds` | 整数 | 必ず |
| `newArticles` | 整数 | 必ず |
| `scored` | 整数 | 必ず |
| `skipped` | 真偽 | 無い時がある |

断り:

- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

ほかの取得が動いている時は、断らずに skipped が真で返る。

### `news.article-star`

記事にスターを付ける、外す。段は `write`。使うパーツ: `news-article`

今の口: `POST /api/rss/articles/{id}/star`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.article.id}` |
| `starred` | 真偽 | 必須 | `true`、`false` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `not found`: 見つかりません。もう消されています。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

### `news.article-read`

記事を既読にする、外す。段は `write`。使うパーツ: `news-article`

今の口: `POST /api/rss/articles/{id}/read`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.article.id}` |
| `read` | 真偽 | 必須 | `true`、`false` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `not found`: 見つかりません。もう消されています。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

### `news.article-summarize`

記事 1 つを AI に要約させる。段は `write`。使うパーツ: `news-article`

今の口: `POST /api/rss/articles/{id}/summarize`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.article.id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `not found`: 見つかりません。もう消されています。
- `要約の生成に失敗しました`: 要約できませんでした。少し待ってから、もう一度試してください。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

### `news.article-score`

記事 1 つを AI に採点し直させる。段は `write`。使うパーツ: `news-article`

今の口: `POST /api/rss/articles/{id}/score`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.article.id}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `score` | 数 (空あり) | 必ず |

断り:

- `not found`: 見つかりません。もう消されています。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

採点できなかった時も 200 で、score が空になる。理由は article.ai_reason。答えの article には、フィードの題と種類が付かない。

## 移る先

`#hub-news`、`#news-latest`、`#news-starred`
