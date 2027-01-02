# 天気の設定 (`weather-settings`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

いつも見る場所と、使う予報サイトです。

開く所: `#weather-settings`

必須パーツ:

- `weather-place`: いつも住んでいる所の天気を見るためです。

## 読む

### `weather-place.show`

いつも天気を見る場所。段は `read`。使うパーツ: `weather-place`

今の口: `GET /api/weather/config`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `fixed_lat` | 数 (空あり) | 無い時がある |
| `fixed_lon` | 数 (空あり) | 無い時がある |

### `weather-sources.list`

予報サイトと、使うか、鍵があるか。段は `read`。使うパーツ: `weather-sources`

今の口: `GET /api/weather/sources`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `has_openweathermap_key` | 真偽 | 必ず |
| `has_weatherapi_key` | 真偽 | 必ず |
| `sources[].available` | 真偽 | 必ず |
| `sources[].enabled` | 真偽 | 必ず |
| `sources[].id` | 文字 | 必ず |
| `sources[].label` | 文字 | 必ず |

1 件も無い時: 「予報サイトがありません。」

鍵の値は返らない。

## 行う

### `weather-place.save`

いつも天気を見る場所を決める。空で送ると、GPS の場所に戻す。段は `write`。使うパーツ: `weather-place`

今の口: `PATCH /api/weather/config`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `lat` | 数 (空あり) | 必須 | 入力欄「緯度」、`null` |
| `lon` | 数 (空あり) | 必須 | 入力欄「経度」、`null` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `lat must be -90..90`: 緯度は、-90 から 90 で入れてください。
- `lon must be -180..180`: 経度は、-180 から 180 で入れてください。
- `lat or lon required`: 緯度と経度の両方を入れてください。

## 移る先

`#weather`、`/ui/database/weather?open=settings`
