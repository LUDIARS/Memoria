# 食事 (`meals`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

写真か名前から、食べた物とカロリーを残します。

開く所: `#meals`

必須パーツ:

- `meal-list`: いつ何を食べたかを、新しい順に見ます。

## 読む

### `setting-flags.get`

機能の入切と、表示の設定。段は `read`。使うパーツ: `meal-switched-off`

今の口: `GET /api/privacy/settings`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `settings.meals_enabled` | 真偽 | 必ず |
| `settings.meals_visible` | 真偽 | 必ず |

### `meals.list`

食事の記録。新しく食べた順。段は `read`。使うパーツ: `meal-list`

今の口: `GET /api/meals`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `limit` | 整数 | 任意 | `{$state.limit\|num}` |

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

1 件も無い時: 「まだ食事の記録はありません。写真か、食べた物の名前から登録してください。」

食事を表示しない設定の時は、空の並びと 0 件を返す。limit は 500 まで。from と to は、記録と同じ形の時刻の文字と、そのまま比べる。additions_json は JSON の文字のまま。

## 移る先

`#meal`、`#meal-new`、`#meals-day`、`#settings-privacy`、`/ui/meals/new/photo`
