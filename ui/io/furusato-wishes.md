# 気になる返礼品 (`furusato-wishes`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#furusato-wishes`

必須パーツ:

- `furusato-wish-list`: 迷っている品を見比べ、寄付したら返礼品へ移します。

## 読む

### `furusato-wishes.list`

気になる返礼品。段は `read`。使うパーツ: `furusato-wish-list`

今の口: `GET /plugins/furusato-nozei/api/bookmarks`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `bookmarks[].amount_yen` | 整数 (空あり) | 無い時がある |
| `bookmarks[].id` | 整数 | 必ず |
| `bookmarks[].municipality` | 文字 (空あり) | 無い時がある |
| `bookmarks[].product_name` | 文字 | 必ず |
| `bookmarks[].status` | `watching` `donated` `dismissed` | 必ず |
| `bookmarks[].url` | 文字 | 必ず |

1 件も無い時: 「気になる品はありません。」

## 行う

### `furusato-wishes.donate`

気になる品を寄付した事にして、返礼品へ移す。段は `write`。使うパーツ: `furusato-wish-list`

今の口: `PATCH /plugins/furusato-nozei/api/bookmarks/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `amount_yen` | 整数 | 必須 | 入力欄「寄付した額 (円)」 |
| `id` | 整数 | 必須 | `{id}` |
| `status` | `donated` | 必須 | `donated` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `not found`: 見つかりません。もう消されています。
- `本文は JSON のオブジェクトで送ってください`: 送った中身を読めませんでした。画面を開き直してください。

年は、渡さなければ今年。続けて押しても、返礼品は 1 つしか作らない。

### `furusato-wishes.dismiss`

気になる品を見送る。段は `write`。使うパーツ: `furusato-wish-list`

今の口: `PATCH /plugins/furusato-nozei/api/bookmarks/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |
| `status` | `dismissed` | 必須 | `dismissed` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `not found`: 見つかりません。もう消されています。
- `本文は JSON のオブジェクトで送ってください`: 送った中身を読めませんでした。画面を開き直してください。

### `furusato-wishes.remove`

気になる品を一覧から消す。段は `human`。行う前に確かめる。使うパーツ: `furusato-wish-list`

今の口: `DELETE /plugins/furusato-nozei/api/bookmarks/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

無い番号でも断らない。

## 移る先

`#furusato`
