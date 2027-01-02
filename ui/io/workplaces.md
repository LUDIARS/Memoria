# 作業場所 (`workplaces`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

よく作業する場所を登録し、いまいる所を記録します。

開く所: `#workplaces`

必須パーツ:

- `workplace-list`: どの場所を登録したかと、その様子を見るためです。

## 読む

### `workplace-rules.show`

いまいる場所の判定を使うか。段は `read`。使うパーツ: `workplace-check-in`

今の口: `GET /api/privacy/settings`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `settings.workplace_geo_enabled` | 真偽 | 必ず |

答えには設定の全部が入る。画面の口は、この 1 つだけを渡す。

### `workplaces.list`

登録した作業場所。段は `read`。使うパーツ: `workplace-list`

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
| `items[].owner_user_name` | 文字 (空あり) | 無い時がある |
| `items[].tags` | 文字 (空あり) | 無い時がある |
| `items[].url` | 文字 (空あり) | 無い時がある |
| `items[].wifi_ssids` | 文字 (空あり) | 無い時がある |

1 件も無い時: 「まだ登録した場所がありません。「場所を足す」から登録できます。」

はじめは 200 件、多くて 500 件。

## 行う

### `workplaces.check-in`

緯度と経度から、いまいる作業場所を記録する。段は `write`。使うパーツ: `workplace-check-in`

今の口: `POST /api/work-locations/checkin`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `latitude` | 数 | 必須 | 入力欄「緯度」 |
| `longitude` | 数 | 必須 | 入力欄「経度」 |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `distance_m` | 数 (空あり) | 無い時がある |
| `matched` | 真偽 | 必ず |
| `workplace.name` | 文字 | 無い時がある |

断り:

- `latitude+longitude required`: 緯度と経度の両方を入れてください。
- `workplace_geo disabled`: いまいる場所の判定を切ってあります。プライバシーの設定で入れてください。

近くに登録した場所が無ければ、いまいる場所は空になる。

## 移る先

`#hub-database`、`#workplace`、`#workplace-new`、`/ui/settings/privacy`
