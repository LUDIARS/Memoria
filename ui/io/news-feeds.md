# フィード (`news-feeds`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

記事を取りに行くサイトを、足す、休ませる、消す所です。

開く所: `#news-feeds`

必須パーツ:

- `news-feed-add`: 読みたいサイトを登録します。
- `news-feed-list`: ちゃんと取れているかを確かめ、要らない物を外します。

## 読む

### `news-feeds.presets`

よく使うフィードの見本。段は `read`。使うパーツ: `news-feed-presets`

今の口: `GET /api/rss/presets`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].category` | 文字 | 必ず |
| `items[].description` | 文字 | 必ず |
| `items[].group` | 形の決まらない値 | 無い時がある |
| `items[].kind` | `rss` `hatena` `google_trends` | 必ず |
| `items[].label` | 文字 | 必ず |
| `items[].url` | 文字 | 必ず |

1 件も無い時: 「見本はありません。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

### `news-feeds.list`

登録してあるフィード。段は `read`。使うパーツ: `news-feed-list`、`news-feed-presets`

今の口: `GET /api/rss/feeds`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items` | 並び | 必ず |
| `items[].article_count` | 整数 | 必ず |
| `items[].category` | 文字 (空あり) | 必ず |
| `items[].enabled` | 整数 | 必ず |
| `items[].id` | 整数 | 必ず |
| `items[].kind` | `rss` `hatena` `google_trends` | 必ず |
| `items[].last_error` | 文字 (空あり) | 必ず |
| `items[].last_fetched_at` | 文字 (空あり) | 必ず |
| `items[].last_status` | `ok` `error` (空あり) | 必ず |
| `items[].title` | 文字 (空あり) | 必ず |
| `items[].unread_count` | 整数 | 必ず |
| `items[].url` | 文字 | 必ず |

1 件も無い時: 「まだ登録していません。」、「フィードがまだありません。上から足すか、よく使うものを選んでください。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

last_status が空なら、まだ一度も取っていない。時刻は時差の印の無い UTC (「2026-01-31 03:04:05」)。画面の口で、終わりに Z を付けて返す。付けないと 9 時間ずれて見える。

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

### `news-feeds.add`

フィードを登録する。段は `write`。使うパーツ: `news-feed-add`、`news-feed-find`、`news-feed-presets`

今の口: `POST /api/rss/feeds`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `url` | 文字、2000 文字まで | 必須 | 入力欄「RSS か Atom のフィードの URL」、`{url}` |
| `category` | 文字、40 文字まで | 任意 | 入力欄「分類」、`{category}` |
| `kind` | `rss` `hatena` `google_trends` | 任意 | `{kind}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `valid http(s) url required`: http:// か https:// で始まる URL を入れてください。
- `url not allowed (internal/private address)`: Memoria を動かしている PC や、同じ網の中の機械の番地は、登録できません。
- `already registered`: このフィードは、もう登録してあります。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

登録した後に、裏で記事を取りに行く。kind を省くと URL から決める。

### `news-feeds.find`

サイトの URL から、登録できるフィードを探す。段は `write`。使うパーツ: `news-feed-find`

今の口: `POST /api/rss/discover`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `url` | 文字、2000 文字まで | 必須 | 入力欄「サイトの URL」 |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items` | 並び | 必ず |
| `items[].alreadyRegistered` | 真偽 | 必ず |
| `items[].kind` | `rss` `hatena` `google_trends` | 必ず |
| `items[].title` | 文字 (空あり) | 必ず |
| `items[].url` | 文字 | 必ず |

断り:

- `valid http(s) url required`: http:// か https:// で始まる URL を入れてください。
- `url not allowed (internal/private address)`: Memoria を動かしている PC や、同じ網の中の機械の番地は、登録できません。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

外のページを 1 回読むだけで、何も残らない。書いている途中の URL で読みに行かないように、押した時だけ呼ぶ操作にした。

### `news-feeds.refresh`

このフィードだけを今すぐ取りに行く。段は `write`。使うパーツ: `news-feed-list`

今の口: `POST /api/rss/feeds/{id}/refresh`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `error` | 文字 | 無い時がある |
| `newCount` | 整数 | 必ず |
| `ok` | 真偽 | 必ず |

断り:

- `not found`: 見つかりません。もう消されています。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

取れなかった時も 200 で、ok が偽になり、error に理由が入る。

### `news-feeds.switch`

フィードを休ませる、また取りに行かせる。段は `write`。使うパーツ: `news-feed-list`

今の口: `PATCH /api/rss/feeds/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |
| `enabled` | 真偽 | 必須 | `false`、`true` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `not found`: 見つかりません。もう消されています。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

### `news-feeds.remove`

フィードと、その記事を消す。段は `human`。行う前に確かめる。使うパーツ: `news-feed-list`

今の口: `DELETE /api/rss/feeds/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid id`: 番号が正しくありません。一覧から開き直してください。
- `not found`: 見つかりません。もう消されています。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

## 移る先

`#hub-news`
