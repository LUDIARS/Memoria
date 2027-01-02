# 知っている宛先 (`endpoints`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

PC の通信の相手を見分けるための一覧です。

開く所: `#endpoints`

必須パーツ:

- `endpoint-list`: 自分で「知っている」とした宛先を見直すためです。

## 読む

### `endpoints.list`

自分で登録した通信の宛先。段は `read`。使うパーツ: `endpoint-list`

今の口: `GET /api/packet-monitor/registered`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].added_at` | ISO 8601 の時刻 | 必ず |
| `items[].key` | 文字 | 必ず |
| `items[].note` | 文字 | 必ず |

1 件も無い時: 「まだ登録した宛先はありません。通信の記録の画面で登録すると、ここに並びます。」

### `endpoints.known`

はじめから入っている、通信の宛先の辞書。段は `read`。使うパーツ: `endpoint-known`

今の口: `GET /api/packet-monitor/well-known`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].match` | 組 | 必ず |
| `items[].match.type` | `host_suffix` `ip_cidr` | 必ず |
| `items[].match.value` | 文字 | 必ず |
| `items[].name` | 文字 | 必ず |

1 件も無い時: 「当てはまる物はありません。」

## 行う

### `endpoints.remove`

登録した宛先を消す。段は `human`。行う前に確かめる。使うパーツ: `endpoint-list`

今の口: `DELETE /api/packet-monitor/registered/{key}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `key` | 文字 | 必須 | `{key}` |

答えの中身は使わない。行えたかどうかだけを見る。

## 移る先

`#hub-database`、`/ui/userapps/packets`
