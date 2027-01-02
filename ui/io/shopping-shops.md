# 見に行く店 (`shopping-shops`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#shopping-shops`

必須パーツ:

- `shopping-schedule`: いつ集めるかを決めます。
- `shopping-shop-list`: どの店を見に行くかを確かめます。

## 読む

### `shopping.config`

見に行く店と、毎日集める時刻。段は `read`。使うパーツ: `shopping-schedule`、`shopping-shop-list`

今の口: `GET /api/shopping/config`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `defaultsVersion` | 整数 | 必ず |
| `enabled` | 真偽 | 必ず |
| `maxItemsPerSource` | 整数 | 必ず |
| `refreshHour` | 整数 | 必ず |
| `sources` | 並び | 必ず |
| `sources[].enabled` | 真偽 | 必ず |
| `sources[].id` | 文字 | 必ず |
| `sources[].kind` | `flyer` `online` `sale` | 必ず |
| `sources[].name` | 文字 | 必ず |
| `sources[].pageUrl` | 文字 | 必ず |
| `sources[].shippingMode` | `page` `free` `in_store` `flat` | 必ず |

1 件も無い時: 「見に行く店がありません。」

## 行う

### `shopping.save-config`

毎日集めるかと、その時刻を保存する。段は `write`。使うパーツ: `shopping-schedule`

今の口: `PUT /api/shopping/config`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `enabled` | 真偽 | 必須 | 入力欄「毎日、お買い得を集める」 |
| `refreshHour` | 整数 | 必須 | 入力欄「集める時刻 (時)」 |
| `defaultsVersion` | 整数 | 必須 | `{$reads.config.defaultsVersion}` |
| `maxItemsPerSource` | 整数 | 必須 | `{$reads.config.maxItemsPerSource}` |
| `sources` | 並び | 必須 | `{$reads.config.sources}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid shopping config`: 店の設定に正しくない所があります。集める時刻は 0 から 23、送料は 0 から 1000000、URL は http:// か https:// で始まる形にしてください。店は 30 までです。

今の口は、設定の全部を置き換える。画面は、読んだ店の並びと件数をそのまま渡し、入切と時刻だけを変える。断る時は、どの欄が違うかを issues に入れて返す。

## 移る先

`#shopping`、`#shopping-shop`、`#shopping-shop-new`
