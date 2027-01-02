# 作業場所を足す (`workplace-new`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

カフェや図書館など、よく作業する場所を登録します。

開く所: `#workplace-new`

必須パーツ:

- `workplace-add`: 登録しておくと、いた時間を場所ごとに見られるためです。

## 読む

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

### `workplaces.add`

作業場所を足す。段は `write`。使うパーツ: `workplace-add`

今の口: `POST /api/work-locations`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `name` | 文字 | 必須 | 入力欄「名前」 |
| `address` | 文字 (空あり) | 任意 | 入力欄「住所」 |
| `latitude` | 数 (空あり) | 任意 | 入力欄「緯度」 |
| `longitude` | 数 (空あり) | 任意 | 入力欄「経度」 |
| `url` | 文字 (空あり) | 任意 | 入力欄「URL」 |
| `tags` | 文字 (空あり) | 任意 | 入力欄「タグ」 |
| `wifi_ssids` | 文字 (空あり) | 任意 | 入力欄「WiFi の名前」 |
| `is_home` | 真偽 | 任意 | 入力欄「自宅」 |
| `radius_m` | 数 (空あり) | 任意 | 入力欄「同じ場所とみなす半径 (m)」 |
| `description` | 文字 (空あり) | 任意 | 入力欄「メモ」 |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `name required`: 名前を書いてください。

半径は 1 m から 50000 m に丸める。自宅は 1 つだけで、ここで自宅にすると、ほかの自宅は外れる。

## 移る先

`#workplaces`、`/ui/database/workplace?open=here`
