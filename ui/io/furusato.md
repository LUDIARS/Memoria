# ふるさと納税 (`furusato`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#furusato`

受け取る値 (`#furusato?名前=値`): `year`

必須パーツ:

- `furusato-summary`: あとどれだけ寄付できるかを確かめます。
- `furusato-gifts`: 寄付した品が届いたかを確かめます。

## 読む

### `furusato.summary`

1 年の寄付の合計と、控除の上限の目安。段は `read`。使うパーツ: `furusato-gifts`、`furusato-summary`

今の口: `GET /plugins/furusato-nozei/api/summary`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `year` | 整数 | 任意 | `{$props.year\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `limitYen` | 整数 | 必ず |
| `remainingYen` | 整数 | 必ず |
| `totalDonatedYen` | 整数 | 必ず |
| `year` | 整数 | 必ず |
| `years` | 整数の並び | 必ず |

年を渡さなければ今年。金額はどれも目安。

### `furusato-gifts.list`

記録した返礼品。段は `read`。使うパーツ: `furusato-gift-list`

今の口: `GET /plugins/furusato-nozei/api/gifts`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `year` | 整数 | 任意 | `{$props.year}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `gifts[].amount_yen` | 整数 | 必ず |
| `gifts[].arrived_at` | 文字 (空あり) | 無い時がある |
| `gifts[].category` | 文字 (空あり) | 無い時がある |
| `gifts[].donated_at` | 文字 (空あり) | 無い時がある |
| `gifts[].expected_ship_end` | 文字 (空あり) | 無い時がある |
| `gifts[].expected_ship_start` | 文字 (空あり) | 無い時がある |
| `gifts[].id` | 整数 | 必ず |
| `gifts[].municipality` | 文字 | 必ず |
| `gifts[].product_name` | 文字 | 必ず |
| `gifts[].source_url` | 文字 (空あり) | 無い時がある |

1 件も無い時: 「{$props.year} 年の記録はまだありません。」

年を渡さなければ、全部の年を返す。

### `furusato.trends`

記録した寄付の移り変わり。段は `read`。使うパーツ: `furusato-trend`

今の口: `GET /api/plugins/furusato-nozei/trends`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `limit` | 整数 | 任意 | `500` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `points` | 並び | 必ず |
| `points[].at` | ISO 8601 の時刻 | 必ず |
| `points[].value` | 数 | 必ず |

1 件も無い時: 「まだありません。」

全部の年を古い順に返す。1 点は、記録した 1 件の額。消した返礼品の分も残っている。

## 行う

### `furusato-gifts.set-arrived`

返礼品が届いた日を入れる、消す。段は `write`。使うパーツ: `furusato-gift-list`

今の口: `PATCH /plugins/furusato-nozei/api/gifts/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |
| `arrived_at` | 文字 (空あり) | 必須 | `null`、入力欄「届いた日」 |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `municipality / product_name は空にできません`: 自治体と返礼品の名前は、空にできません。
- `not found`: 見つかりません。もう消されています。
- `本文は JSON のオブジェクトで送ってください`: 送った中身を読めませんでした。画面を開き直してください。

### `furusato-gifts.remove`

返礼品の記録を消す。段は `human`。行う前に確かめる。使うパーツ: `furusato-gift-list`

今の口: `DELETE /plugins/furusato-nozei/api/gifts/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

無い番号でも断らない。寄付の移り変わりの記録は消えずに残る。

## 移る先

`#furusato`、`#furusato-advice`、`#furusato-gift-new`、`#furusato-income`、`#furusato-wishes`
