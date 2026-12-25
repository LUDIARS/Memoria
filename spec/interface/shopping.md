# shopping — セールの巡回と、最安の検索

登録した店のページを読み、品と値段を集める。正本は `native/server/src/shopping/`。店のページはどれも、外から届く番地だけを読む。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `同じ端末` |
| 使う相手 | `browser` (画面 `/ui/shopping`) |
| `waitMs` | 1000 |

## Offer

`sourceId, sourceName, sourceKind, title, url, priceYen, shippingYen, totalYen, shippingEvidence, saleLabel, observedAt`。`shippingYen` と `totalYen` は、送料が分からなければ null。`shippingEvidence` は送料を決めた根拠の文。

## shopping.config.read

| 項目 | 内容 |
|---|---|
| 目的 | 店の設定を読む |
| 口 | `GET /api/shopping/config` |
| 副作用 | なし |

要求の項目は無い。

成功は `200` で、設定そのもの。

| 項目 | 型 | 値域 |
|---|---|---|
| `defaultsVersion` | 整数 | 始めから入れておく店の一覧の版 |
| `enabled` | 真偽 | 毎日の巡回をするか |
| `refreshHour` | 整数 | 0〜23 |
| `maxItemsPerSource` | 整数 | 1〜20 |
| `sources` | 配列 | 30 件まで。`id` は重ならない |

`sources` の一つは `id` と `name` (80 文字まで)、`kind` (`flyer`、`online`、`sale`)、`pageUrl` (http(s))、`searchUrlTemplate` (`{query}` を含む URL か null)、`shippingMode` (`page`、`free`、`in_store`、`flat`)、`flatShippingYen` (0〜1000000 の整数か null。`flat` では必須)、`enabled`。

| 入力・状況 | 期待結果 |
|---|---|
| 何も設定していない | 始めから入っている店 |

## shopping.config.replace

| 項目 | 内容 |
|---|---|
| 目的 | 店の設定を置き換える |
| 口 | `PUT /api/shopping/config` |
| 副作用 | 設定の全体を書き換える |

`shopping.config.read` と同じ形の全体を送る。`defaultsVersion` だけは省ける。

成功は `200` で、残した設定。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid shopping config` | 0 | 形が合わない。`issues: { path, code, message, … }[]` に場所が入る | `issues` の場所を直す |

| 入力・状況 | 期待結果 |
|---|---|
| `{ enabled: 5 }` | 400、`issues` に 4 件 |

## shopping.deal.read

| 項目 | 内容 |
|---|---|
| 目的 | 最後に集めたセールを読む |
| 口 | `GET /api/shopping/deals` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { digest }`。`digest` は `date, generatedAt, items:Offer[], failures: { sourceId, sourceName, message }[]` か null。

| 入力・状況 | 期待結果 |
|---|---|
| 一度も集めていない | `{ digest: null }` |

## shopping.deal.refresh

| 項目 | 内容 |
|---|---|
| 目的 | 今すぐセールを集める |
| 口 | `POST /api/shopping/deals/refresh` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | 集めた品を残す |
| `timeoutMs` | 250000。店 30 件を 4 件ずつ、1 件 30 秒の 8 回分と余裕 |
| `retainMs` | 3600000 |
| `durable` | `true` |
| `cancel` | `cooperative` |
| 同時に進める数 | 1 (検索と毎日の巡回も数える)。超えたら `CHAIN_BUSY` |

### 要求

要求の項目は無い。

### チェーンの形

```text
shopping-refresh
├─ crawl                                      店をまとめる
│  └─ shop × 有効な店の数 (上限 30、並列 4)   店のページを読む
└─ save   after crawl                         並べて残す
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `shop`。`key` は `sourceId` | - | 任意 | `count:整数, offers:Offer[]` (設定の `maxItemsPerSource` 件まで) | `shop-unreachable` (再試行可)、`no-offers` (再試行不可。品を読み取れない。巡回だけ)。理由の文は `failures` に入る | 自分から、店のページ | 2 秒、上限 30 秒 |
| `save` | `crawl` | 必須 | `items:整数, failures:整数` | `all-failed` (再試行可) | 自分 | 0.05 秒、上限 5 秒 |

- 深さは 3。単位の数は最大 33。
- 一つの店が失敗しても、ほかは止めない。全部の店で失敗したら、`save` を `all-failed` にして前の結果を残す。

### 応答とエラー

成功の `data` は `date, items:整数, failures`。品は店ごとの単位にあり、並べたものは [`shopping.deal.read`](#shoppingdealread) で読む。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 409 `shopping crawl already running` (新しい口では `CHAIN_BUSY`) | 1 | 巡回か検索の途中 | 終わるのを待つ |
| 503 `stopping` | 1 | 本体が止まる途中 | 起動してから出し直す |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 店が 2 つで、すぐ答える | `succeeded` の応答一つ |
| 10 秒かかる | 1 秒で `pending`、店ごとに push |
| 1 店が 403 | その `shop` だけ `failed`、根は `succeeded` |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 全部の店を読み終えるまで答えない (最大 240 秒)。`200 { digest }`。全部の店で失敗すると 500 `Internal Server Error` (`text/plain`) で、理由が画面に出ない |
| 今の相手 | `/ui/shopping` |
| 変わること | 店ごとに届く。全部の失敗も理由が分かる |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## shopping.search

| 項目 | 内容 |
|---|---|
| 目的 | 品の名前で、店を横断して最安を探す |
| 口 | `POST /api/shopping/search` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | なし。品の名前を、登録した店へ送る |
| `timeoutMs` | 250000。`shopping.deal.refresh` と同じ |
| `retainMs` | 3600000 |
| `durable` | `false` |
| `cancel` | `cooperative` |
| 同時に進める数 | 1。同じ `query` なら、動いている検索に相乗りする。違えば `CHAIN_BUSY` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `query` | 文字列 | 必須 | 空白を除いて 1〜120 文字 |

### チェーンの形

```text
shopping-search
└─ shop × 有効な店の数 (上限 30、並列 4)   店のページを読む
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `shop`。`key` は `sourceId` | - | 任意 | `count:整数, offers:Offer[]` (設定の `maxItemsPerSource` 件まで) | `shop-unreachable` (再試行可)、`no-offers` (再試行不可。品を読み取れない。巡回だけ)。理由の文は `failures` に入る | 自分から、店のページ | 2 秒、上限 30 秒 |

- 深さは 2。単位の数は最大 31。
- 途中の結果は、まだ最安が決まっていない。画面はそう書いて見せる。

### 応答とエラー

成功の `data` は `query, searchedAt, winner:Offer か null, offers:Offer[], failures`。送料の分かる品のうち、合計の一番安いものが `winner` になる。`offers` は安い順で、1 通に入らない分 (合わせて 200 KiB を超える分) は後ろから落とす。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `商品名を1〜120文字で入力してください` | 0 | 空か長い | 直す |
| 429 `shopping crawl already running` (新しい口では `CHAIN_BUSY`) | 1 | ほかの検索か巡回の途中 | 5 秒待って出し直す |
| 503 `stopping` | 1 | 本体が止まる途中 | 起動してから出し直す |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 見つからない | `succeeded`、`winner: null, offers: []` |
| 10 秒かかる | 1 秒で `pending`、店ごとに push |
| 全部の店で失敗する | `failures` に全部入り、根は `succeeded` |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 全部の店を読み終えるまで答えない (最大 240 秒)。動いているときは 429 と `retry-after: 5` |
| 今の相手 | `/ui/shopping` |
| 変わること | 店ごとに届く |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |
