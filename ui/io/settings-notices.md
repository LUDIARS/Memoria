# 通知 (`settings-notices`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

日記ができた時などに、端末へ知らせます。

開く所: `#settings-notices`

必須パーツ:

- `setting-device-list`: どの端末に通知が届くかを確かめます。

## 読む

### `setting-devices.list`

通知を受け取る端末。段は `read`。使うパーツ: `setting-device-list`

今の口: `GET /api/push/subscriptions`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].created_at` | 文字 | 必ず |
| `items[].id` | 整数 | 必ず |
| `items[].label` | 文字 (空あり) | 無い時がある |
| `items[].revoked_at` | 文字 (空あり) | 無い時がある |
| `items[].user_agent` | 文字 (空あり) | 無い時がある |

1 件も無い時: 「登録した端末はまだありません。」

created_at は世界標準時で、時刻の帯の印が付いていない。

## 行う

### `setting-devices.test`

登録した端末の全部へ、試しの通知を送る。段は `human`。行う前に確かめる。使うパーツ: `setting-device-list`

今の口: `POST /api/push/test`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `errors` | 並び | 必ず |
| `revoked` | 整数 | 必ず |
| `sent` | 整数 | 必ず |

### `setting-devices.remove`

端末の通知をやめる。段は `human`。行う前に確かめる。使うパーツ: `setting-device-list`

今の口: `DELETE /api/push/subscriptions/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid id`: 番号が正しくありません。一覧から開き直してください。
- `not found`: 見つかりません。もう消されています。

## 移る先

`/ui/settings/notices`
