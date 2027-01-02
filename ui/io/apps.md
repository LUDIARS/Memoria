# アプリの辞書 (`apps`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

使ったアプリが何の物かを覚えておきます。

開く所: `#apps`

必須パーツ:

- `app-list`: 仕事の時間やゲームの時間を、正しく数えるためです。

## 読む

### `apps.list`

使ったアプリと、その分類。段は `read`。使うパーツ: `app-list`

今の口: `GET /api/activity/applications`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].description` | 文字 (空あり) | 無い時がある |
| `items[].kind` | 文字 (空あり) | 無い時がある |
| `items[].name` | 文字 (空あり) | 無い時がある |
| `items[].process_name` | 文字 | 必ず |
| `items[].status` | `pending` `done` `error` | 必ず |
| `items[].user_edited` | 整数 | 必ず |

1 件も無い時: 「当てはまるアプリはありません。設定で「PC アプリ使用統計」を入れると、使ったアプリがここに並びます。」

1000 件まで。時刻は UTC の「YYYY-MM-DD HH:MM:SS」で、時間帯の印が無い。画面の口が ISO 8601 (末尾 Z) に直して渡す。

## 移る先

`#app-detail`、`#hub-database`
