# 作業場所を直す (`workplace`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

作業場所 1 つの位置と説明を直します。

開く所: `#workplace`

受け取る値 (`#workplace?名前=値`): `id`

必須パーツ:

- `workplace-edit`: 位置や WiFi の名前が変わった時に、直すためです。

## 読む

### `workplaces.list`

登録した作業場所。段は `read`。使うパーツ: `workplace-edit`

今の口: `GET /api/work-locations`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].address` | 文字 (空あり) | 無い時がある |
| `items[].description` | 文字 (空あり) | 無い時がある |
| `items[].id` | 整数 | 必ず |
| `items[].is_home` | 整数 | 必ず |
| `items[].latitude` | 数 (空あり) | 無い時がある |
| `items[].longitude` | 数 (空あり) | 無い時がある |
| `items[].name` | 文字 | 必ず |
| `items[].radius_m` | 数 (空あり) | 無い時がある |
| `items[].tags` | 文字 (空あり) | 無い時がある |
| `items[].url` | 文字 (空あり) | 無い時がある |
| `items[].wifi_ssids` | 文字 (空あり) | 無い時がある |

1 件も無い時: 「この場所は、もうありません。」

はじめは 200 件、多くて 500 件。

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

## 行う

### `workplaces.edit`

作業場所を直す。段は `write`。行う前に確かめる。使うパーツ: `workplace-edit`

今の口: `PATCH /api/work-locations/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `name` | 文字 | 任意 | 入力欄「名前」 |
| `address` | 文字 (空あり) | 任意 | 入力欄「住所」 |
| `latitude` | 数 (空あり) | 任意 | 入力欄「緯度」 |
| `longitude` | 数 (空あり) | 任意 | 入力欄「経度」 |
| `url` | 文字 (空あり) | 任意 | 入力欄「URL」 |
| `tags` | 文字 (空あり) | 任意 | 入力欄「タグ」 |
| `wifi_ssids` | 文字 (空あり) | 任意 | 入力欄「WiFi の名前」 |
| `radius_m` | 数 (空あり) | 任意 | 入力欄「同じ場所とみなす半径 (m)」 |
| `description` | 文字 (空あり) | 任意 | 入力欄「メモ」 |
| `id` | 整数 | 必須 | `{id}` |
| `is_home` | 真偽 | 任意 | `true`、`false` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `not found`: 見つかりません。もう消されています。

送った欄だけが変わる。半径は 1 m から 50000 m に丸める。自宅は 1 つだけで、ここで自宅にすると、ほかの自宅は外れる。

### `workplaces.remove`

作業場所の登録を消す。段は `human`。行う前に確かめる。使うパーツ: `workplace-edit`

今の口: `DELETE /api/work-locations/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `not found`: 見つかりません。もう消されています。

## 移る先

`#workplaces`、`/ui/database/workplace?open={id}`
