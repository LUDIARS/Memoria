# お買い物 (`shopping`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#shopping`

必須パーツ:

- `shopping-search`: 買う前に、送料込みでどこが安いかを比べます。
- `shopping-deals`: チラシとセールを、店を回らずに見ます。

## 読む

### `shopping.deals`

いちばん新しい、お買い得の一覧。段は `read`。使うパーツ: `shopping-deals`

今の口: `GET /api/shopping/deals`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `digest` | 組 (空あり) | 必ず |
| `digest.date` | 文字 | 無い時がある |
| `digest.failures` | 並び | 無い時がある |
| `digest.failures[].message` | 文字 | 無い時がある |
| `digest.failures[].sourceId` | 文字 | 無い時がある |
| `digest.failures[].sourceName` | 文字 | 無い時がある |
| `digest.generatedAt` | ISO 8601 の時刻 | 無い時がある |
| `digest.items[].priceYen` | 数 | 無い時がある |
| `digest.items[].saleLabel` | 文字 (空あり) | 無い時がある |
| `digest.items[].shippingYen` | 数 (空あり) | 無い時がある |
| `digest.items[].sourceName` | 文字 | 無い時がある |
| `digest.items[].title` | 文字 | 無い時がある |
| `digest.items[].totalYen` | 数 (空あり) | 無い時がある |
| `digest.items[].url` | 文字 | 無い時がある |

1 件も無い時: 「{$props.empty}」

まだ集めていなければ digest が null。

## 行う

### `shopping.search`

商品の名前で各店を見に行き、送料込みで比べる。段は `write`。使うパーツ: `shopping-search`

今の口: `POST /api/shopping/search`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `query` | 文字、120 文字まで | 必須 | 入力欄「商品の名前」 |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `failures` | 並び | 必ず |
| `failures[].message` | 文字 | 必ず |
| `failures[].sourceId` | 文字 | 必ず |
| `failures[].sourceName` | 文字 | 必ず |
| `offers` | 並び | 必ず |
| `offers[].priceYen` | 数 | 必ず |
| `offers[].saleLabel` | 文字 (空あり) | 無い時がある |
| `offers[].shippingYen` | 数 (空あり) | 無い時がある |
| `offers[].sourceName` | 文字 | 必ず |
| `offers[].title` | 文字 | 必ず |
| `offers[].totalYen` | 数 (空あり) | 無い時がある |
| `offers[].url` | 文字 | 必ず |
| `query` | 文字 | 必ず |
| `winner` | 組 (空あり) | 必ず |
| `winner.sourceName` | 文字 | 無い時がある |
| `winner.totalYen` | 数 (空あり) | 無い時がある |
| `winner.url` | 文字 | 無い時がある |

断り:

- `商品名を1〜120文字で入力してください`: 商品の名前を、1 文字から 120 文字で入れてください。
- `shopping crawl already running`: いま、店を見に行っています。終わるまで待ってください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。

結果はどこにも残らない。送料まで分かった候補が無ければ winner は null。

### `shopping.refresh`

いま店を見に行って、お買い得を集め直す。段は `write`。使うパーツ: `shopping-deals`

今の口: `POST /api/shopping/deals/refresh`

渡す物は無い。

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `shopping crawl already running`: いま、店を見に行っています。終わるまで待ってください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。

## 移る先

`#shopping-shops`
