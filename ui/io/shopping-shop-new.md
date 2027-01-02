# 見に行く店を足す (`shopping-shop-new`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#shopping-shop-new`

必須パーツ:

- `shopping-shop-new`: 近所の店やよく使う通販を足します。

## 行う

### `shopping-shops.add`

見に行く店を足す。段は `write`。使うパーツ: `shopping-shop-new`

**Memoria (C++) に、まだ口が無い。** 今の口は、店の並びの全部を 1 度に置き換える。1 店だけを足す、直す、外す組み立ては、今の画面のコード (ui/shopping/screens.cpp と ui/source_settings/source_config.cpp) にある。 想定する口: `POST /api/shopping/config/sources`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `name` | 文字、80 文字まで | 必須 | 入力欄「店の名前」 |
| `kind` | `flyer` `online` `sale` | 必須 | 入力欄「種類」 |
| `pageUrl` | 文字、2000 文字まで | 必須 | 入力欄「チラシかセールのページ」 |
| `searchUrlTemplate` | 文字 (空あり) | 任意 | 入力欄「商品を探すページ」 |
| `shippingMode` | `page` `free` `in_store` `flat` | 必須 | 入力欄「送料」 |
| `flatShippingYen` | 整数 (空あり) | 任意 | 入力欄「決まった送料 (円)」 |
| `enabled` | 真偽 | 必須 | 入力欄「この店を見に行く」 |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `id` | 文字 | 必ず |

断り:

- `invalid shopping config`: 店の設定に正しくない所があります。集める時刻は 0 から 23、送料は 0 から 1000000、URL は http:// か https:// で始まる形にしてください。店は 30 までです。

店は 30 まで。番号は口が振る。

## 移る先

`#shopping-shop`、`#shopping-shops`
