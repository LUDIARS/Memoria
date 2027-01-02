# 写真なしで食事を登録する (`meal-new`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#meal-new`

必須パーツ:

- `meal-new`: 写真を撮り忘れた食事も残します。

## 行う

### `meals.add-by-hand`

写真なしで食事を記録する。段は `write`。使うパーツ: `meal-new`

今の口: `POST /api/meals/manual`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `description` | 文字 | 必須 | 入力欄「食べた物」 |
| `eaten_at` | ISO 8601 の時刻 | 任意 | 入力欄「食べた時刻」 |
| `calories` | 数 | 任意 | 入力欄「カロリー (kcal)」 |
| `lat` | 数 | 任意 | 入力欄「場所の緯度」 |
| `lon` | 数 | 任意 | 入力欄「場所の経度」 |
| `user_note` | 文字 | 任意 | 入力欄「メモ」 |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `meal.id` | 整数 | 必ず |

断り:

- `meals are disabled`: 食事を記録しない設定です。設定の「記録と表示」で変えられます。
- `json body required`: 送った中身を読めませんでした。画面を開き直してください。
- `description (string) required`: 食べた物を書いてください。

カロリーを書かず、自動の推定を入れてあれば、後から AI が入れる。時刻を書かなければ今。場所を書かなければ GPS の記録から入れる。

## 移る先

`#meal`、`#meals`、`/ui/meals/new/photo`
