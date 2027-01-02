# 日付で食事を探す (`meals-day`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#meals-day`

必須パーツ:

- `meal-day`: その日に何を食べたかを見ます。

## 読む

### `meals.of-day`

1 日の食事の記録。段は `read`。使うパーツ: `meal-day-list`

**Memoria (C++) に、まだ口が無い。** 今の口は、時刻の文字の範囲で絞る。日付から、その日の始まりと終わりの時刻を作る所は、今の画面のコード (ui/meals/meal_cards.cpp) にだけある。日付を受けて、サーバの時刻の帯で切る口が要る。 想定する口: `GET /api/meals?date={date}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 必須 | `{$props.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `meals[].additions_json` | 文字 (空あり) | 無い時がある |
| `meals[].ai_status` | `pending` `done` `error` | 必ず |
| `meals[].calories` | 整数 (空あり) | 無い時がある |
| `meals[].description` | 文字 (空あり) | 無い時がある |
| `meals[].eaten_at` | ISO 8601 の時刻 | 必ず |
| `meals[].id` | 整数 | 必ず |
| `meals[].location_label` | 文字 (空あり) | 無い時がある |
| `meals[].user_corrected_calories` | 整数 (空あり) | 無い時がある |
| `meals[].user_corrected_description` | 文字 (空あり) | 無い時がある |
| `meals[].user_note` | 文字 (空あり) | 無い時がある |
| `total` | 整数 | 必ず |

1 件も無い時: 「この日の食事の記録はありません。」

## 移る先

`#meal`、`#meals`
