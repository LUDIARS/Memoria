# アプリ (`app-detail`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

アプリ 1 つの名前、種類、説明を直します。

開く所: `#app-detail`

受け取る値 (`#app-detail?名前=値`): `process`

必須パーツ:

- `app-edit`: AI の分類が違う時に、直すためです。

## 読む

### `apps.list`

使ったアプリと、その分類。段は `read`。使うパーツ: `app-edit`

今の口: `GET /api/activity/applications`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].classified_at` | 文字 (空あり) | 無い時がある |
| `items[].description` | 文字 (空あり) | 無い時がある |
| `items[].error` | 文字 (空あり) | 無い時がある |
| `items[].kind` | 文字 (空あり) | 無い時がある |
| `items[].name` | 文字 (空あり) | 無い時がある |
| `items[].process_name` | 文字 | 必ず |
| `items[].status` | `pending` `done` `error` | 必ず |

1 件も無い時: 「このアプリは見つかりません。」

1000 件まで。時刻は UTC の「YYYY-MM-DD HH:MM:SS」で、時間帯の印が無い。画面の口が ISO 8601 (末尾 Z) に直して渡す。

## 行う

### `apps.edit`

アプリの表示名、種類、説明を直す。段は `write`。使うパーツ: `app-edit`

今の口: `PATCH /api/activity/applications/{processName}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `name` | 文字 | 任意 | 入力欄「表示する名前」 |
| `kind` | 文字 | 任意 | 入力欄「種類」 |
| `description` | 文字 | 任意 | 入力欄「説明」 |
| `process` | 文字 | 必須 | `{process_name}` |

答えの中身は使わない。行えたかどうかだけを見る。

空の文で送った欄は空になる。口は番地の名前をもう一度戻して読む。画面の口は、2 回包んで渡す。

### `apps.classify`

AI に分類し直させ、終わるまで待つ。段は `write`。使うパーツ: `app-edit`

今の口: `POST /api/activity/applications/{processName}/classify-now`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `process` | 文字 | 必須 | `{process_name}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。

AI が失敗した時は、その理由がそのまま断りの語になるので、言い換え表に書けない。自分で直した欄は変わらない。口は番地の名前をもう一度戻して読む。画面の口は、2 回包んで渡す。

## 移る先

`#apps`
