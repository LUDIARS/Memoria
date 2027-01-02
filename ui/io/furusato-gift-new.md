# 返礼品を記録する (`furusato-gift-new`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#furusato-gift-new`

必須パーツ:

- `furusato-gift-new`: 寄付した品と額を、忘れないうちに残します。

## 行う

### `furusato-gifts.add`

寄付した返礼品を記録する。段は `write`。使うパーツ: `furusato-gift-new`

今の口: `POST /plugins/furusato-nozei/api/gifts`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `municipality` | 文字 | 必須 | 入力欄「自治体」 |
| `product_name` | 文字 | 必須 | 入力欄「返礼品の名前」 |
| `amount_yen` | 整数 | 必須 | 入力欄「寄付した額 (円)」 |
| `category` | 文字 | 任意 | 入力欄「分類」 |
| `year` | 整数 | 任意 | 入力欄「年」 |
| `donated_at` | 文字 | 任意 | 入力欄「寄付した日」 |
| `expected_ship_start` | 文字 | 任意 | 入力欄「発送の予定の初め」 |
| `expected_ship_end` | 文字 | 任意 | 入力欄「発送の予定の終わり」 |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `gift.product_name` | 文字 | 必ず |

断り:

- `municipality / product_name / amount_yen は必須`: 自治体、返礼品の名前、寄付した額を入れてください。
- `本文は JSON のオブジェクトで送ってください`: 送った中身を読めませんでした。画面を開き直してください。

年と寄付した日は、渡さなければ今年と今日。

## 移る先

`#furusato`
