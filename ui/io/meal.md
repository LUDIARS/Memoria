# 食事 1 件 (`meal`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#meal`

受け取る値 (`#meal?名前=値`): `id`

必須パーツ:

- `meal-view`: 写真と、AI が読み取った中身を確かめます。
- `meal-fix`: 読み取りが違った時に、自分で直します。
- `meal-addition-add`: 後から食べた物も、同じ食事に足します。

## 読む

### `meals.get`

食事 1 件。段は `read`。使うパーツ: `meal-fix`、`meal-view`

今の口: `GET /api/meals/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `meal.ai_error` | 文字 (空あり) | 無い時がある |
| `meal.ai_status` | `pending` `done` `error` | 必ず |
| `meal.calories` | 整数 (空あり) | 無い時がある |
| `meal.description` | 文字 (空あり) | 無い時がある |
| `meal.eaten_at` | ISO 8601 の時刻 | 必ず |
| `meal.eaten_at_source` | `manual` `exif` `post` | 必ず |
| `meal.lat` | 数 (空あり) | 無い時がある |
| `meal.location_label` | 文字 (空あり) | 無い時がある |
| `meal.lon` | 数 (空あり) | 無い時がある |
| `meal.photo_path` | 文字 | 必ず |
| `meal.user_corrected_calories` | 整数 (空あり) | 無い時がある |
| `meal.user_corrected_description` | 文字 (空あり) | 無い時がある |
| `meal.user_note` | 文字 (空あり) | 無い時がある |

断り:

- `meals are hidden`: 食事を画面に出さない設定です。設定の「記録と表示」で変えられます。
- `not found`: 見つかりません。もう消されています。

### `meal-additions.list`

1 件の食事に追加した物と、足したカロリー。段は `read`。使うパーツ: `meal-addition-list`

**Memoria (C++) に、まだ口が無い。** 今の答えでは、追加した物が JSON の文字 (additions_json) の中にあり、画面の宣言から読めない。足した合計も、今の画面のコードが計算している。 想定する口: `GET /api/meals/{id}/additions`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].added_at` | ISO 8601 の時刻 (空あり) | 無い時がある |
| `items[].calories` | 整数 (空あり) | 無い時がある |
| `items[].index` | 整数 | 必ず |
| `items[].name` | 文字 | 必ず |
| `total_calories` | 整数 (空あり) | 無い時がある |

1 件も無い時: 「追加で食べた物はありません。」

断り:

- `meals are hidden`: 食事を画面に出さない設定です。設定の「記録と表示」で変えられます。
- `not found`: 見つかりません。もう消されています。

## 行う

### `meals.reanalyze`

写真か名前から、AI がもう一度調べる。段は `write`。使うパーツ: `meal-view`

今の口: `POST /api/meals/{id}/reanalyze`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `meals are disabled`: 食事を記録しない設定です。設定の「記録と表示」で変えられます。
- `not found`: 見つかりません。もう消されています。

### `meals.remove`

食事の記録と写真を消す。段は `human`。行う前に確かめる。使うパーツ: `meal-view`

今の口: `DELETE /api/meals/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `meals are disabled`: 食事を記録しない設定です。設定の「記録と表示」で変えられます。
- `not found`: 見つかりません。もう消されています。

### `meals.edit`

食事の記録を直す。段は `write`。使うパーツ: `meal-fix`

今の口: `PATCH /api/meals/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `user_corrected_description` | 文字 | 任意 | 入力欄「食べた物」 |
| `user_corrected_calories` | 数 (空あり) | 任意 | 入力欄「カロリー (kcal)」 |
| `id` | 整数 | 必須 | `{$props.id\|num}` |
| `eaten_at` | ISO 8601 の時刻 | 任意 | 入力欄「食べた時刻」 |
| `lat` | 数 (空あり) | 任意 | 入力欄「緯度」 |
| `lon` | 数 (空あり) | 任意 | 入力欄「経度」 |
| `user_note` | 文字 | 任意 | 入力欄「メモ」 |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `meals are disabled`: 食事を記録しない設定です。設定の「記録と表示」で変えられます。
- `not found`: 見つかりません。もう消されています。
- `json body required`: 送った中身を読めませんでした。画面を開き直してください。

書いた欄だけを直す。内容を変え、同じ時にカロリーを空にすると、AI が推定し直す。緯度と経度は、両方とも数か、両方とも空の時だけ効く。

### `meal-additions.add`

追加で食べた物を足す。段は `write`。使うパーツ: `meal-addition-add`

今の口: `POST /api/meals/{id}/additions`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `name` | 文字、200 文字まで | 必須 | 入力欄「食べた物」 |
| `calories` | 数 | 任意 | 入力欄「カロリー (kcal)」 |
| `id` | 整数 | 必須 | `{$props.id\|num}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `meals are disabled`: 食事を記録しない設定です。設定の「記録と表示」で変えられます。
- `not found`: 見つかりません。もう消されています。
- `json body required`: 送った中身を読めませんでした。画面を開き直してください。
- `name (string) required`: 食べた物を書いてください。
- `name too long (max 200)`: 食べた物は、200 文字までにしてください。

### `meal-additions.edit`

追加で食べた物を直す。段は `write`。使うパーツ: `meal-addition-list`

今の口: `PATCH /api/meals/{id}/additions/{idx}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `name` | 文字、200 文字まで | 任意 | 入力欄「食べた物」 |
| `calories` | 数 (空あり) | 任意 | 入力欄「カロリー (kcal)」 |
| `id` | 整数 | 必須 | `{$props.id\|num}` |
| `idx` | 整数 | 必須 | `{index}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `meals are disabled`: 食事を記録しない設定です。設定の「記録と表示」で変えられます。
- `not found`: 見つかりません。もう消されています。
- `index out of range`: その品は、もうありません。画面を開き直してください。
- `json body required`: 送った中身を読めませんでした。画面を開き直してください。

番号は並びの位置 (0 から)。前の物が消えると、後ろの番号が 1 つずつ詰まる。

### `meal-additions.remove`

追加で食べた物を消す。段は `human`。行う前に確かめる。使うパーツ: `meal-addition-list`

今の口: `DELETE /api/meals/{id}/additions/{idx}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |
| `idx` | 整数 | 必須 | `{index}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `meals are disabled`: 食事を記録しない設定です。設定の「記録と表示」で変えられます。
- `not found`: 見つかりません。もう消されています。
- `index out of range`: その品は、もうありません。画面を開き直してください。

## 移る先

`#meals`、`/api/meals/{$props.id}/photo`
