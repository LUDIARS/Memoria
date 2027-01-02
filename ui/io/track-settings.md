# 位置の受け取り方 (`track-settings`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

端末から位置が届いているかを見て、つなぎ方を決めます。

開く所: `#track-settings`

必須パーツ:

- `track-source`: 軌跡が出ない時に、届いているかを確かめるためです。

## 読む

### `track-source.show`

端末から位置が届いているか。段は `read`。使うパーツ: `track-source`

今の口: `GET /api/external/stats`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `location.active` | 真偽 | 必ず |
| `location.configured` | 真偽 | 必ず |
| `location.count_24h` | 整数 | 必ず |
| `location.count_7d` | 整数 | 必ず |
| `location.device_count` | 整数 | 必ず |
| `location.latest` | 文字 (空あり) | 無い時がある |

### `workplace-wifi.show`

Memoria を動かしている PC の接続と、そこから決めた作業場所。段は `read`。使うパーツ: `workplace-wifi`

今の口: `GET /api/wifi/current`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `bssid` | 文字 (空あり) | 無い時がある |
| `source` | `wifi` `wired` (空あり) | 無い時がある |
| `ssid` | 文字 (空あり) | 無い時がある |
| `supported` | 真偽 | 必ず |
| `wired` | 真偽 | 無い時がある |
| `workplace.name` | 文字 | 無い時がある |

断り:

- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。

判定を切っている時は supported が false で、ほかの欄は無い。

### `track-key.show`

位置を受ける口の鍵があるか。段は `read`。使うパーツ: `track-key`

今の口: `GET /api/locations/settings`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `has_key` | 真偽 | 必ず |

口は鍵の頭と終わりも返すが、画面の口は渡さない。

## 移る先

`#tracks`、`/ui/settings/api`、`/ui/worklog/tracks`
