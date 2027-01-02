# 1 日の体と移動 (`diary-day-health`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

この日の食事、使った力、移動です。

開く所: `#diary-day-health`

受け取る値 (`#diary-day-health?名前=値`): `date`

必須パーツ:

- `diary-meals`: この日に何をどれだけ食べたかを見ます。
- `diary-calories`: 食べ過ぎか、足りないかを知ります。

## 読む

### `diary.day`

1 日の日記と、その日の記録の集計。段は `read`。使うパーツ: `diary-calories`、`diary-meals`

今の口: `GET /api/diary/{date}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 必須 | `{$props.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `live_metrics.caloric_balance` | 組 (空あり) | 必ず |
| `live_metrics.caloric_balance.bmr` | 数 | 無い時がある |
| `live_metrics.caloric_balance.diff_vs_expenditure` | 数 (空あり) | 無い時がある |
| `live_metrics.caloric_balance.diff_vs_target` | 数 (空あり) | 無い時がある |
| `live_metrics.caloric_balance.expenditure_total` | 数 | 無い時がある |
| `live_metrics.caloric_balance.intake` | 数 (空あり) | 無い時がある |
| `live_metrics.caloric_balance.profile.activity_level` | 文字 | 無い時がある |
| `live_metrics.caloric_balance.profile.age` | 数 | 無い時がある |
| `live_metrics.caloric_balance.profile.height_cm` | 数 | 無い時がある |
| `live_metrics.caloric_balance.profile.sex` | `male` `female` | 無い時がある |
| `live_metrics.caloric_balance.profile.weight_kg` | 数 | 無い時がある |
| `live_metrics.caloric_balance.tdee` | 数 | 無い時がある |
| `live_metrics.caloric_balance.walking_kcal` | 数 | 無い時がある |
| `live_metrics.meals[].additions[].calories` | 数 (空あり) | 必ず |
| `live_metrics.meals[].additions[].name` | 文字 | 必ず |
| `live_metrics.meals[].description` | 文字 (空あり) | 必ず |
| `live_metrics.meals[].eaten_at` | 文字 | 必ず |
| `live_metrics.meals[].id` | 整数 | 必ず |
| `live_metrics.meals[].total_calories` | 数 (空あり) | 必ず |
| `live_metrics.meals_nutrients` | 組 (空あり) | 必ず |
| `live_metrics.meals_nutrients.carbs_g` | 数 | 無い時がある |
| `live_metrics.meals_nutrients.fat_g` | 数 | 無い時がある |
| `live_metrics.meals_nutrients.fiber_g` | 数 | 無い時がある |
| `live_metrics.meals_nutrients.protein_g` | 数 | 無い時がある |
| `live_metrics.meals_nutrients.sodium_mg` | 数 | 無い時がある |
| `live_metrics.meals_nutrients.sugar_g` | 数 | 無い時がある |
| `live_metrics.meals_pfc_label` | 文字 (空あり) | 必ず |
| `live_metrics.meals_total_calories` | 数 (空あり) | 必ず |

1 件も無い時: 「この日の食事の記録はありません。」、「足した物はありません。」

断り:

- `invalid date`: 日付を、2026-01-31 の形で入れてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

日記の無い日も 200 で、status が absent になる。live_metrics には、ブックマーク、ディグ、止まっていた時間、アプリ、ゲーム、GPS の集計も入る (画面は別の口で読むか、使わない)。時刻の欄は時差の印の無い UTC (「2026-01-31 03:04:05」)。画面の口で、終わりに Z を付けて返す。付けないと 9 時間ずれて見える。

### `diary.movement`

この日に歩いた時間、乗り物、滞在の長さ。段は `read`。使うパーツ: `diary-movement`

**Memoria (C++) に、まだ口が無い。** 今は GPS の点の全部を読んで、サーバの画面が速さから分けている (`native/server/src/ui/diary/movement.cpp`)。画面で推し量らない決まりなので、結果の欄を返す口が要る。 想定する口: `GET /api/diary/{date}/movement`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 必須 | `{$props.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `hasPoints` | 真偽 | 必ず |
| `homeMinutes` | 整数 | 必ず |
| `places[].minutes` | 整数 | 必ず |
| `places[].name` | 文字 | 必ず |
| `ridingMinutes` | 整数 | 必ず |
| `unknownMinutes` | 整数 | 必ず |
| `walkingMinutes` | 整数 | 必ず |
| `workplaceMinutes` | 整数 | 必ず |

1 件も無い時: 「作業場所にいた記録はありません。」

断り:

- `invalid date`: 日付を、2026-01-31 の形で入れてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

places は自宅を除き、長い順。

## 移る先

`#diary`、`#diary-day`、`#diary-day-records`、`#meal`、`#meals`、`#settings-profile`、`#tracks`
