# 見に行く店 1 つ (`shopping-shop`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#shopping-shop`

受け取る値 (`#shopping-shop?名前=値`): `id`

必須パーツ:

- `shopping-shop-edit`: 店のページが変わった時に直し、行かない店を外します。

## 読む

### `shopping.config`

見に行く店と、毎日集める時刻。段は `read`。使うパーツ: `shopping-shop-edit`

今の口: `GET /api/shopping/config`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `sources[].enabled` | 真偽 | 必ず |
| `sources[].flatShippingYen` | 整数 (空あり) | 無い時がある |
| `sources[].id` | 文字 | 必ず |
| `sources[].kind` | `flyer` `online` `sale` | 必ず |
| `sources[].name` | 文字 | 必ず |
| `sources[].pageUrl` | 文字 | 必ず |
| `sources[].searchUrlTemplate` | 文字 (空あり) | 無い時がある |
| `sources[].shippingMode` | `page` `free` `in_store` `flat` | 必ず |

1 件も無い時: 「この店は、もう設定にありません。」

## 行う

### `shopping-shops.save`

見に行く店を直す。段は `write`。使うパーツ: `shopping-shop-edit`

**Memoria (C++) に、まだ口が無い。** 今の口は、店の並びの全部を 1 度に置き換える。1 店だけを足す、直す、外す組み立ては、今の画面のコード (ui/shopping/screens.cpp と ui/source_settings/source_config.cpp) にある。 想定する口: `PUT /api/shopping/config/sources/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `name` | 文字、80 文字まで | 必須 | 入力欄「店の名前」 |
| `kind` | `flyer` `online` `sale` | 必須 | 入力欄「種類」 |
| `pageUrl` | 文字、2000 文字まで | 必須 | 入力欄「チラシかセールのページ」 |
| `searchUrlTemplate` | 文字 (空あり) | 任意 | 入力欄「商品を探すページ」 |
| `shippingMode` | `page` `free` `in_store` `flat` | 必須 | 入力欄「送料」 |
| `flatShippingYen` | 整数 (空あり) | 任意 | 入力欄「決まった送料 (円)」 |
| `enabled` | 真偽 | 必須 | 入力欄「この店を見に行く」 |
| `id` | 文字 | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid shopping config`: 店の設定に正しくない所があります。集める時刻は 0 から 23、送料は 0 から 1000000、URL は http:// か https:// で始まる形にしてください。店は 30 までです。
- `not found`: 見つかりません。もう消されています。

### `shopping-shops.remove`

見に行く店から外す。段は `human`。行う前に確かめる。使うパーツ: `shopping-shop-edit`

**Memoria (C++) に、まだ口が無い。** 今の口は、店の並びの全部を 1 度に置き換える。1 店だけを足す、直す、外す組み立ては、今の画面のコード (ui/shopping/screens.cpp と ui/source_settings/source_config.cpp) にある。 想定する口: `DELETE /api/shopping/config/sources/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 文字 | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `not found`: 見つかりません。もう消されています。

## 移る先

`#shopping-shops`
